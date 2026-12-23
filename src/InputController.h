#pragma once

#include <windows.h>
#include <mutex>
#include <unordered_set>
#include <vector>

class InputController {
public:
    void Press(WORD vk, int holdMs = 20) {
        Down(vk);
        Sleep(holdMs);
        Up(vk);
    }

    void Release(WORD vk) {
        Up(vk);
    }

    void Down(WORD vk) {
        if (vk == 0 || held_.count(vk)) return;
        held_.insert(vk);
        SendScan(vk, false);
    }

    void Up(WORD vk) {
        if (vk == 0 || !held_.count(vk)) return;
        held_.erase(vk);
        SendScan(vk, true);
    }

    void ReleaseAll() {
        const std::vector<WORD> keys(held_.begin(), held_.end());
        for (WORD vk : keys) Up(vk);
        held_.clear();
    }

    void Reset() {
        ReleaseAll();
    }

    bool IsHeld(WORD vk) const { return held_.count(vk) != 0; }
    int FailedSends() const { return failedSends_; }
    DWORD LastError() const { return lastError_; }

private:
    // Arrow and navigation keys share scan codes with the numpad; without the extended flag the game sees numpad keys.
    static bool IsExtendedKey(WORD vk) {
        switch (vk) {
            case VK_LEFT: case VK_RIGHT: case VK_UP: case VK_DOWN:
            case VK_INSERT: case VK_DELETE: case VK_HOME: case VK_END: case VK_PRIOR: case VK_NEXT:
            case VK_RCONTROL: case VK_RMENU:
                return true;
            default:
                return false;
        }
    }

    void SendScan(WORD vk, bool up) {
        INPUT input{};
        input.type = INPUT_KEYBOARD;
        input.ki.wScan = static_cast<WORD>(MapVirtualKeyW(vk, MAPVK_VK_TO_VSC));
        input.ki.dwFlags = KEYEVENTF_SCANCODE | (up ? KEYEVENTF_KEYUP : 0) | (IsExtendedKey(vk) ? KEYEVENTF_EXTENDEDKEY : 0);
        if (SendInput(1, &input, sizeof(INPUT)) != 1) {
            lastError_ = GetLastError();
            ++failedSends_;
        }
    }

    std::unordered_set<WORD> held_;
    int failedSends_ = 0;
    DWORD lastError_ = 0;
};
