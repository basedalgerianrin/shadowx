#include "keyboard.h"

#include <hidsdi.h>
#include <setupapi.h>

#include <algorithm>
#include <cstdio>
#include <vector>

#pragma comment(lib, "hid.lib")
#pragma comment(lib, "setupapi.lib")

namespace {

constexpr USHORT kVendor = 0x3151;
constexpr USHORT kProduct = 0x4015;
constexpr uint32_t kDeviceId = 938;

// Opens the HID path if it is the keyboard's vendor interface, else INVALID_HANDLE_VALUE.
HANDLE openIfVendorInterface(const wchar_t* path) {
    HANDLE h = CreateFileW(path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return h;

    HIDD_ATTRIBUTES attributes{sizeof(attributes)};
    PHIDP_PREPARSED_DATA parsed = nullptr;
    bool match = false;
    if (HidD_GetAttributes(h, &attributes) && attributes.VendorID == kVendor &&
        attributes.ProductID == kProduct && HidD_GetPreparsedData(h, &parsed)) {
        HIDP_CAPS caps{};
        match = HidP_GetCaps(parsed, &caps) == HIDP_STATUS_SUCCESS && caps.UsagePage == 0xFFFF &&
                caps.Usage == 2 && caps.FeatureReportByteLength == 65;
        HidD_FreePreparsedData(parsed);
    }
    if (match) return h;
    CloseHandle(h);
    return INVALID_HANDLE_VALUE;
}

HANDLE findKeyboard() {
    GUID hid;
    HidD_GetHidGuid(&hid);
    HDEVINFO list = SetupDiGetClassDevsW(&hid, nullptr, nullptr, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    if (list == INVALID_HANDLE_VALUE) return INVALID_HANDLE_VALUE;

    HANDLE found = INVALID_HANDLE_VALUE;
    SP_DEVICE_INTERFACE_DATA item{sizeof(item)};
    for (DWORD i = 0; found == INVALID_HANDLE_VALUE &&
                      SetupDiEnumDeviceInterfaces(list, nullptr, &hid, i, &item);
         ++i) {
        DWORD size = 0;
        SetupDiGetDeviceInterfaceDetailW(list, &item, nullptr, 0, &size, nullptr);
        std::vector<BYTE> buffer(size);
        auto* detail = reinterpret_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_W*>(buffer.data());
        detail->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W);
        if (SetupDiGetDeviceInterfaceDetailW(list, &item, detail, size, nullptr, nullptr)) {
            found = openIfVendorInterface(detail->DevicePath);
        }
    }
    SetupDiDestroyDeviceInfoList(list);
    return found;
}

void printReport(const proto::Report& r) {
    std::printf("dry-run:");
    for (int i = 0; i < 48; ++i) std::printf(" %02X", r[i]);
    std::printf("\n");
}

}  // namespace

bool Keyboard::open() {
    if (dryRun_) return true;
    close();
    handle_ = findKeyboard();
    if (handle_ == INVALID_HANDLE_VALUE) return false;
    proto::Report reply{};
    if (!query(proto::idPacket(), reply) || proto::parseId(reply) != kDeviceId) {
        close();
        return false;
    }
    return true;
}

bool Keyboard::alive() {
    if (dryRun_) return true;
    HIDD_ATTRIBUTES attributes{sizeof(attributes)};
    if (handle_ != INVALID_HANDLE_VALUE && HidD_GetAttributes(handle_, &attributes)) return true;
    close();
    return false;
}

void Keyboard::close() {
    if (handle_ != INVALID_HANDLE_VALUE) CloseHandle(handle_);
    handle_ = INVALID_HANDLE_VALUE;
}

bool Keyboard::send(const proto::Report& report) {
    if (dryRun_) {
        printReport(report);
        return true;
    }
    if (handle_ == INVALID_HANDLE_VALUE) return false;
    BYTE buffer[65] = {};  // byte 0 is the report ID, always 0
    std::copy(report.begin(), report.end(), buffer + 1);
    if (HidD_SetFeature(handle_, buffer, sizeof(buffer))) return true;
    close();
    return false;
}

bool Keyboard::query(const proto::Report& request, proto::Report& reply) {
    if (dryRun_ || !send(request)) return false;
    Sleep(50);
    BYTE buffer[65] = {};
    if (!HidD_GetFeature(handle_, buffer, sizeof(buffer))) return false;
    std::copy(buffer + 1, buffer + 65, reply.begin());
    return true;
}

bool Keyboard::setLed(const proto::Led& led) {
    if (!send(proto::ledPacket(led))) return false;
    Sleep(100);  // the keyboard stores the setting; give it time
    return true;
}

bool Keyboard::setPicture(const proto::Picture& picture) {
    for (const auto& page : proto::picturePackets(picture)) {
        if (!send(page)) return false;
        Sleep(50);
    }
    Sleep(200);
    return true;
}

bool Keyboard::sendLevels(const proto::Levels32& levels) { return send(proto::musicPacket(levels)); }

std::wstring dataDir() {
    wchar_t path[MAX_PATH];
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    std::wstring full(path);
    return full.substr(0, full.find_last_of(L'\\') + 1);
}

bool ensureBackup(Keyboard& kb) {
    if (kb.dryRun()) return true;
    const std::wstring file = dataDir() + L"backup.bin";
    if (GetFileAttributesW(file.c_str()) != INVALID_FILE_ATTRIBUTES) return true;

    proto::Report reply{};
    if (!kb.query(proto::getLedPacket(), reply) || reply[0] != 0x87) return false;
    FILE* out = nullptr;
    if (_wfopen_s(&out, file.c_str(), L"wb") != 0 || !out) return false;
    bool ok = std::fwrite(reply.data(), 1, reply.size(), out) == reply.size();
    std::fclose(out);
    return ok;
}
