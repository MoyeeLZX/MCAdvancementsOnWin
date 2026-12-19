#pragma once

#include <windows.h>
#include <commctrl.h>
#include <string>
#include <vector>
#include <map>
#include <thread>
#include <atomic>
#include <mmsystem.h>
#include <psapi.h>
#include <fstream>
#include <gdiplus.h>
#include "resource.h"
#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "psapi.lib")
#pragma comment(lib, "gdiplus.lib")

#define WM_ADVANCEMENT_TRIGGERED (WM_USER + 100)

// 成就列表默认更新源
constexpr const wchar_t* DEFAULT_ADV_UPDATE_URL =
    L"https://raw.githubusercontent.com/MoyeeLZX/MCAdvancementsOnWin/refs/heads/main/repo/adv.json";

// 关闭窗口时的默认动作
#define CLOSE_ACTION_MIN   0   // 最小化到托盘（后台运行）
#define CLOSE_ACTION_EXIT  1   // 退出程序

enum AdvancementTriggerType {
    TRIGGER_NONE = 0,
    TRIGGER_WINDOW_TITLE,
    TRIGGER_PROCESS_NAME
};

struct Advancement {
    std::wstring id;
    std::wstring num;
    std::wstring title;
    std::wstring description;
    std::wstring triggerDescription;
    std::wstring triggerValue;
    AdvancementTriggerType triggerType;
    std::wstring iconBase64;  // Base64编码的图标数据
    bool completed = false;
};

// 通知窗口数据结构体
struct NotificationData {
    Advancement* pAdv;
    Gdiplus::Bitmap* pBitmap;
    Gdiplus::Bitmap* pIconBitmap;  // Base64解码后的成就图标
    std::wstring* pFontPath;  // 字体文件路径（可选）
    HBITMAP hDib = NULL;      // 合成好的 32 位带 Alpha 位图，交给 UpdateLayeredWindow 使用
};

// 设置管理器
class SettingsManager {
private:
    std::wstring configFilePath;
    bool soundEnabled;
    bool showTriggerInfo;
    bool clickNotifyToShow;  // 点击成就通知是否唤出主界面
    bool darkMode;           // 深色模式（菜单、窗口背景、列表等都换成深色调）
    int closeAction;       // CLOSE_ACTION_MIN / CLOSE_ACTION_EXIT
    bool closeNoPrompt;    // 关闭时是否不再询问
    std::wstring updateUrl;  // 成就列表更新源

public:
    SettingsManager() : soundEnabled(true), showTriggerInfo(false),
        clickNotifyToShow(true), darkMode(false),
        closeAction(CLOSE_ACTION_EXIT), closeNoPrompt(false),
        updateUrl(DEFAULT_ADV_UPDATE_URL) {
        WCHAR exePath[MAX_PATH];
        GetModuleFileName(NULL, exePath, MAX_PATH);
        std::wstring exeDir = std::wstring(exePath).substr(0, std::wstring(exePath).find_last_of(L"\\/"));
        configFilePath = exeDir + L"\\setting.config";
    }

    void LoadSettings() {
        soundEnabled = true;
        showTriggerInfo = false;
        clickNotifyToShow = true;
        darkMode = false;
        closeAction = CLOSE_ACTION_EXIT;
        closeNoPrompt = false;
        updateUrl = DEFAULT_ADV_UPDATE_URL;

        std::wifstream file(configFilePath);
        if (file.is_open()) {
            std::wstring line;
            while (std::getline(file, line)) {
                size_t pos = line.find(L'=');
                if (pos != std::wstring::npos) {
                    std::wstring key = line.substr(0, pos);
                    std::wstring value = line.substr(pos + 1);

                    if (key == L"sound") {
                        soundEnabled = (value == L"1" || value == L"true");
                    }
                    else if (key == L"show_trigger") {
                        showTriggerInfo = (value == L"1" || value == L"true");
                    }
                    else if (key == L"click_notify") {
                        clickNotifyToShow = (value == L"1" || value == L"true");
                    }
                    else if (key == L"dark_mode") {
                        darkMode = (value == L"1" || value == L"true");
                    }
                    else if (key == L"close_action") {
                        closeAction = (value == L"1") ? CLOSE_ACTION_EXIT : CLOSE_ACTION_MIN;
                    }
                    else if (key == L"close_no_prompt") {
                        closeNoPrompt = (value == L"1" || value == L"true");
                    }
                    else if (key == L"update_url" && !value.empty()) {
                        updateUrl = value;
                    }
                }
            }
            file.close();
        }
    }

    void SaveSettings() {
        std::wofstream file(configFilePath);
        if (file.is_open()) {
            file << L"sound=" << (soundEnabled ? L"1" : L"0") << std::endl;
            file << L"show_trigger=" << (showTriggerInfo ? L"1" : L"0") << std::endl;
            file << L"click_notify=" << (clickNotifyToShow ? L"1" : L"0") << std::endl;
            file << L"dark_mode=" << (darkMode ? L"1" : L"0") << std::endl;
            file << L"close_action=" << (closeAction == CLOSE_ACTION_EXIT ? L"1" : L"0") << std::endl;
            file << L"close_no_prompt=" << (closeNoPrompt ? L"1" : L"0") << std::endl;
            file << L"update_url=" << updateUrl << std::endl;
            file.close();
        }
    }

    bool IsSoundEnabled() const { return soundEnabled; }
    void SetSoundEnabled(bool enabled) { soundEnabled = enabled; }

    bool IsShowTriggerInfo() const { return showTriggerInfo; }
    void SetShowTriggerInfo(bool show) { showTriggerInfo = show; }

    bool IsClickNotifyToShow() const { return clickNotifyToShow; }
    void SetClickNotifyToShow(bool enable) { clickNotifyToShow = enable; }

    bool IsDarkMode() const { return darkMode; }
    void SetDarkMode(bool enable) { darkMode = enable; }

    int GetCloseAction() const { return closeAction; }
    void SetCloseAction(int action) { closeAction = action; }
    bool IsCloseNoPrompt() const { return closeNoPrompt; }
    void SetCloseNoPrompt(bool noPrompt) { closeNoPrompt = noPrompt; }

    const std::wstring& GetUpdateUrl() const { return updateUrl; }
    void SetUpdateUrl(const std::wstring& url) { updateUrl = url; }

    void UpdateSoundMenuItem(HWND hWnd, HMENU hMenu) {
        if (hMenu) {
            UINT checkState = soundEnabled ? MF_CHECKED : MF_UNCHECKED;
            CheckMenuItem(hMenu, IDM_SETTINGS_SOUND, checkState);
        }
    }

    void UpdateAllMenuItems(HWND hWnd) {
        HMENU hMenu = GetMenu(hWnd);
        if (hMenu) {
            UpdateSoundMenuItem(hWnd, hMenu);
            CheckMenuItem(hMenu, IDM_SETTINGS_SHOW_TRIGGER, showTriggerInfo ? MF_CHECKED : MF_UNCHECKED);
            CheckMenuItem(hMenu, IDM_SETTINGS_CLICK_NOTIFY, clickNotifyToShow ? MF_CHECKED : MF_UNCHECKED);
            CheckMenuItem(hMenu, IDM_SETTINGS_DARK_MODE, darkMode ? MF_CHECKED : MF_UNCHECKED);
        }
    }
};

class AdvancementManager {
private:
    std::vector<Advancement> advancements;
    std::map<std::wstring, bool> completedAdvancements;
    std::wstring saveFilePath;
    std::wstring jsonFilePath;
    HWND hMainWnd;
    HWND hListCompleted;
    HWND hListUncompleted;
    std::wstring version;  //版本信息

    std::thread monitorThread;
    std::atomic<bool> monitoring;

    bool CheckWindowTitle(const std::wstring& targetTitle);
    bool CheckProcessExists(const std::wstring& processName);
    bool LoadAdvancementsFromJSON();
    void LoadAdvancements();
    void SaveAdvancements();
    void MonitoringThread();

public:
    AdvancementManager(HWND hWnd);
    ~AdvancementManager();

    void Initialize();
    void TriggerAdvancement(const std::wstring& id);
    void ShowAdvancementNotification(const Advancement& adv);
    void UpdateLists();
    void StartMonitoring();
    void StopMonitoring();
    void CheckAndTriggerAdvancements();
    const std::wstring& GetVersion() const { return version; }  // 获取版本信息

    static void PlaySoundAsync(const std::wstring& soundPath);
};
