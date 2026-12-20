#include <windows.h>
#include <commctrl.h>
#include <shobjidl.h>
#include <wrl/client.h>

#include <array>
#include <string>
#include <string_view>

#include "skeeto_setup_resources.h"

namespace {
constexpr wchar_t kTitle[] = L"Skeeto Setup";
constexpr wchar_t kEngine[] = L"Skeeto\\Maintain.ps1";
constexpr int kInstall = 100;
constexpr int kUninstall = 101;
constexpr int kClean = 102;
constexpr int kBrowse = 103;
constexpr size_t kOutputLimit = 16384;

struct Language {
    bool chinese;

    const wchar_t* Text(const wchar_t* zh, const wchar_t* en) const {
        return chinese ? zh : en;
    }
};

struct Handle {
    HANDLE value = nullptr;
    Handle() = default;
    explicit Handle(HANDLE handle) : value(handle == INVALID_HANDLE_VALUE ? nullptr : handle) {}
    ~Handle() { if (value) CloseHandle(value); }
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;
};

std::wstring PackageDirectory() {
    wchar_t path[32768];
    const DWORD length = GetModuleFileNameW(nullptr, path, ARRAYSIZE(path));
    if (!length || length == ARRAYSIZE(path)) return {};
    return std::wstring(path, std::wstring_view(path, length).find_last_of(L'\\') + 1);
}

bool Exists(const std::wstring& path, bool directory = false) {
    const DWORD attributes = GetFileAttributesW(path.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES &&
        ((attributes & FILE_ATTRIBUTE_DIRECTORY) != 0) == directory;
}

bool IsGameDirectory(const std::wstring& root) {
    return !root.empty() && Exists(root + L"\\left4dead2.exe") &&
        Exists(root + L"\\bin\\engine.dll") && Exists(root + L"\\left4dead2", true);
}

std::wstring PowerShellPath() {
    wchar_t windows[MAX_PATH];
    const UINT length = GetWindowsDirectoryW(windows, ARRAYSIZE(windows));
    if (!length || length >= ARRAYSIZE(windows)) return {};
    BOOL wow64 = FALSE;
    IsWow64Process(GetCurrentProcess(), &wow64);
    return std::wstring(windows, length) + (wow64 ? L"\\Sysnative" : L"\\System32") +
        L"\\WindowsPowerShell\\v1.0\\powershell.exe";
}

// These are filesystem paths, so only trailing backslashes need escaping
// before the closing quote of a Windows process argument.
std::wstring QuotePath(const std::wstring& path) {
    const size_t suffix = path.size() - (path.find_last_not_of(L'\\') + 1);
    return L"\"" + path + std::wstring(suffix, L'\\') + L"\"";
}

std::wstring DecodeOutput(std::string_view bytes) {
    // Trimming the byte buffer may leave a partial UTF-8 character at the start.
    while (!bytes.empty() && (static_cast<unsigned char>(bytes.front()) & 0xc0) == 0x80)
        bytes.remove_prefix(1);
    const int size = static_cast<int>(bytes.size());
    if (!size) return {};
    const int count = MultiByteToWideChar(CP_UTF8, 0, bytes.data(), size, nullptr, 0);
    std::wstring result(count, L'\0');
    if (count) MultiByteToWideChar(CP_UTF8, 0, bytes.data(), size, result.data(), count);
    return result;
}

struct Maintenance {
    const Language& lang;
    const std::wstring& package;
    const wchar_t* mode;
    const std::wstring& gameRoot;
    Handle output;
    Handle process;
    std::string log;
    DWORD launchError = ERROR_SUCCESS;
    DWORD exitCode = ERROR_GEN_FAILURE;
    bool done = false;

    DWORD Start() {
        const std::wstring exe = PowerShellPath();
        if (exe.empty()) return ERROR_FILE_NOT_FOUND;
        std::wstring args = QuotePath(exe) +
            L" -NoLogo -NoProfile -NonInteractive -ExecutionPolicy Bypass -File " +
            QuotePath(package + kEngine) + L" -Mode " + mode +
            L" -NonInteractive -SetupOutput -Language " + (lang.chinese ? L"zh" : L"en") +
            L" -PayloadRoot " + QuotePath(package);
        if (!gameRoot.empty()) args += L" -GameRoot " + QuotePath(gameRoot);

        SECURITY_ATTRIBUTES security{sizeof(security), nullptr, TRUE};
        Handle writer;
        if (!CreatePipe(&output.value, &writer.value, &security, 0) ||
            !SetHandleInformation(output.value, HANDLE_FLAG_INHERIT, 0)) return GetLastError();
        Handle input(CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                 &security, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
        if (!input.value) return GetLastError();
        STARTUPINFOW startup{};
        startup.cb = sizeof(startup);
        startup.dwFlags = STARTF_USESTDHANDLES;
        startup.hStdInput = input.value;
        startup.hStdOutput = writer.value;
        startup.hStdError = writer.value;
        PROCESS_INFORMATION child{};
        if (!CreateProcessW(exe.c_str(), args.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW,
                            nullptr, package.c_str(), &startup, &child)) return GetLastError();
        CloseHandle(child.hThread);
        process.value = child.hProcess;
        return ERROR_SUCCESS;
    }

    bool ReadAvailable() {
        char buffer[4096];
        // Limit work per UI timer tick and retain the most recent diagnostics.
        for (int chunk = 0; chunk < 4; ++chunk) {
            DWORD available = 0;
            DWORD read = 0;
            if (!PeekNamedPipe(output.value, nullptr, 0, nullptr, &available, nullptr) || !available ||
                !ReadFile(output.value, buffer, available < sizeof(buffer) ? available : sizeof(buffer),
                          &read, nullptr) || !read) return true;
            log.append(buffer, read);
            if (log.size() > kOutputLimit) log.erase(0, log.size() - kOutputLimit);
        }
        return false;
    }

    static HRESULT CALLBACK OnProgress(HWND window, UINT message, WPARAM, LPARAM, LONG_PTR data) {
        auto& run = *reinterpret_cast<Maintenance*>(data);
        switch (message) {
        case TDN_CREATED:
            SendMessageW(window, TDM_ENABLE_BUTTON, IDCANCEL, FALSE);
            SendMessageW(window, TDM_SET_PROGRESS_BAR_MARQUEE, TRUE, 0);
            run.launchError = run.Start();
            break;
        case TDN_TIMER:
            if (run.launchError || (run.ReadAvailable() &&
                WaitForSingleObject(run.process.value, 0) == WAIT_OBJECT_0 && run.ReadAvailable())) {
                if (!run.launchError) GetExitCodeProcess(run.process.value, &run.exitCode);
                run.done = true;
                SendMessageW(window, TDM_ENABLE_BUTTON, IDCANCEL, TRUE);
                PostMessageW(window, TDM_CLICK_BUTTON, IDCANCEL, 0);
            }
            break;
        case TDN_BUTTON_CLICKED:
            return run.done ? S_OK : S_FALSE;
        }
        return S_OK;
    }
};

TASKDIALOGCONFIG Dialog(const wchar_t* heading, const wchar_t* text = nullptr) {
    TASKDIALOGCONFIG config{};
    config.cbSize = sizeof(config);
    config.pszWindowTitle = kTitle;
    config.pszMainInstruction = heading;
    config.pszContent = text;
    config.cxWidth = 295;
    return config;
}

void Message(const wchar_t* heading, const wchar_t* text, PCWSTR icon,
             const std::wstring& details = {}) {
    auto dialog = Dialog(heading, text);
    dialog.pszMainIcon = icon;
    dialog.dwCommonButtons = TDCBF_OK_BUTTON;
    if (!details.empty()) dialog.pszExpandedInformation = details.c_str();
    if (FAILED(TaskDialogIndirect(&dialog, nullptr, nullptr, nullptr)))
        MessageBoxW(nullptr, text, kTitle, MB_OK | MB_ICONERROR);
}

int ChooseAction(const Language& lang) {
    const TASKDIALOG_BUTTON buttons[] = {
        {kInstall, lang.Text(L"安装 / 修复\n安装 Skeeto，或修复已有安装。",
                            L"Install / Repair\nSet up Skeeto or repair an existing installation.")},
        {kUninstall, lang.Text(L"卸载\n移除 Skeeto，保留设置和自定义素材。",
                              L"Uninstall\nRemove Skeeto and keep settings and custom assets.")},
        {kClean, lang.Text(L"清理\n清理已知残留，保留 Skeeto。",
                          L"Clean up\nRemove known leftovers and keep Skeeto.")},
    };
    auto dialog = Dialog(lang.Text(L"安装与维护", L"Installation and maintenance"));
    dialog.hInstance = GetModuleHandleW(nullptr);
    dialog.pszMainIcon = MAKEINTRESOURCEW(IDI_SKEETO_SETUP);
    dialog.dwCommonButtons = TDCBF_CANCEL_BUTTON;
    dialog.dwFlags = TDF_USE_COMMAND_LINKS;
    dialog.pButtons = buttons;
    dialog.cButtons = ARRAYSIZE(buttons);
    dialog.nDefaultButton = kInstall;
    int choice = IDCANCEL;
    if (FAILED(TaskDialogIndirect(&dialog, &choice, nullptr, nullptr)))
        MessageBoxW(nullptr, lang.Text(L"无法打开安装向导。", L"Could not open the setup wizard."),
                    kTitle, MB_OK | MB_ICONERROR);
    return choice;
}

std::wstring Browse(const Language& lang, const std::wstring& current) {
    Microsoft::WRL::ComPtr<IFileOpenDialog> dialog;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(&dialog)))) return {};
    if (FAILED(dialog->SetOptions(FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST)))
        return {};
    dialog->SetTitle(lang.Text(L"选择 Left 4 Dead 2 游戏目录", L"Select the Left 4 Dead 2 game folder"));
    if (!current.empty()) {
        Microsoft::WRL::ComPtr<IShellItem> folder;
        if (SUCCEEDED(SHCreateItemFromParsingName(current.c_str(), nullptr, IID_PPV_ARGS(&folder))))
            dialog->SetFolder(folder.Get());
    }
    if (FAILED(dialog->Show(nullptr))) return {};
    Microsoft::WRL::ComPtr<IShellItem> selected;
    if (FAILED(dialog->GetResult(&selected))) return {};
    PWSTR path = nullptr;
    if (FAILED(selected->GetDisplayName(SIGDN_FILESYSPATH, &path))) return {};
    const std::wstring result(path);
    CoTaskMemFree(path);
    return result;
}

void RunMaintenance(Maintenance& run, const wchar_t* heading) {
    auto dialog = Dialog(heading);
    dialog.dwFlags = TDF_CALLBACK_TIMER | TDF_SHOW_MARQUEE_PROGRESS_BAR;
    dialog.dwCommonButtons = TDCBF_CANCEL_BUTTON;
    dialog.pfCallback = Maintenance::OnProgress;
    dialog.lpCallbackData = reinterpret_cast<LONG_PTR>(&run);
    if (FAILED(TaskDialogIndirect(&dialog, nullptr, nullptr, nullptr)))
        run.launchError = ERROR_GEN_FAILURE;
}

std::wstring SelectRoot(const Language& lang, const std::wstring& package, const wchar_t* action) {
    const std::wstring empty;
    Maintenance discovery{lang, package, L"Locate", empty};
    RunMaintenance(discovery, lang.Text(L"正在查找游戏目录…", L"Finding the game folder…"));
    std::wstring root;
    if (!discovery.launchError && !discovery.exitCode) {
        root = DecodeOutput(discovery.log);
        root.erase(root.find_last_not_of(L"\r\n") + 1);
        if (!IsGameDirectory(root)) root.clear();
    }
    for (;;) {
        const TASKDIALOG_BUTTON buttons[] = {
            {IDOK, action},
            {kBrowse, lang.Text(L"浏览…", L"Browse…")},
        };
        const bool ready = !root.empty();
        auto dialog = Dialog(lang.Text(L"确认 Left 4 Dead 2 游戏目录", L"Confirm the Left 4 Dead 2 game folder"),
                             ready ? root.c_str() : lang.Text(L"请选择游戏根目录，目录内应有 left4dead2.exe。",
                                                             L"Select the game folder containing left4dead2.exe."));
        dialog.dwCommonButtons = TDCBF_CANCEL_BUTTON;
        dialog.pButtons = buttons + (ready ? 0 : 1);
        dialog.cButtons = ready ? 2 : 1;
        dialog.nDefaultButton = kBrowse;
        int choice = IDCANCEL;
        if (FAILED(TaskDialogIndirect(&dialog, &choice, nullptr, nullptr)) || choice == IDCANCEL)
            return {};
        if (choice == IDOK) return root;
        const auto selected = Browse(lang, root);
        if (selected.empty()) continue;
        if (IsGameDirectory(selected)) {
            root = selected;
        } else {
            Message(lang.Text(L"所选目录不是游戏根目录", L"The selected folder is not the game folder"),
                    lang.Text(L"请选择包含 left4dead2.exe、bin\\engine.dll 和 left4dead2 文件夹的目录。",
                              L"Select the folder containing left4dead2.exe, bin\\engine.dll and the left4dead2 folder."),
                    TD_WARNING_ICON);
        }
    }
}

int Setup(const Language& lang) {
    const std::wstring package = PackageDirectory();
    if (package.empty() || !Exists(package + kEngine) ||
        !Exists(package + L"Skeeto\\Manifest.json")) {
        Message(lang.Text(L"安装包不完整", L"The setup package is incomplete"),
                lang.Text(L"请先解压完整安装包，再双击 Skeeto Setup.exe。",
                          L"Extract the complete package, then open Skeeto Setup.exe."), TD_ERROR_ICON);
        return 1;
    }
    const int choice = ChooseAction(lang);
    const wchar_t* mode;
    const wchar_t* action;
    const wchar_t* progress;
    const wchar_t* success;
    switch (choice) {
    case kInstall:
        mode = L"Migrate";
        action = lang.Text(L"安装 / 修复", L"Install / Repair");
        progress = lang.Text(L"正在安装 / 修复 Skeeto…", L"Installing or repairing Skeeto…");
        success = lang.Text(L"现在可以从 Steam 启动游戏。", L"You can now launch the game through Steam.");
        break;
    case kUninstall:
        mode = L"Uninstall";
        action = lang.Text(L"卸载", L"Uninstall");
        progress = lang.Text(L"正在卸载 Skeeto…", L"Uninstalling Skeeto…");
        success = lang.Text(L"卸载完成。设置和自定义素材已保留。",
                            L"Uninstall complete. Settings and custom assets were kept.");
        break;
    case kClean:
        mode = L"Clean";
        action = lang.Text(L"清理", L"Clean up");
        progress = lang.Text(L"正在清理已知残留…", L"Cleaning up known leftovers…");
        success = lang.Text(L"清理完成。Skeeto 和用户文件已保留。",
                            L"Cleanup complete. Skeeto and user files were kept.");
        break;
    default:
        return 0;
    }
    const auto root = SelectRoot(lang, package, action);
    if (root.empty()) return 0;
    Maintenance run{lang, package, mode, root};
    RunMaintenance(run, progress);
    if (run.launchError) {
        const std::wstring details = L"Win32: " + std::to_wstring(run.launchError);
        Message(lang.Text(L"无法启动维护程序", L"Could not start maintenance"),
                lang.Text(L"无法启动 Windows PowerShell。", L"Windows PowerShell could not start."),
                TD_ERROR_ICON, details);
        return 1;
    }
    const auto details = DecodeOutput(run.log);
    if (run.exitCode) {
        // The child reports the actual conflict (including a running game) in its output.
        const auto last = details.find_last_not_of(L"\r\n");
        const auto start = details.find_last_of(L"\n", last);
        const auto reason = last == std::wstring::npos ? std::wstring{} :
            details.substr(start + 1, last - (start + 1) + 1);
        Message(lang.Text(L"操作未完成", L"Operation did not complete"),
                reason.empty() ? lang.Text(L"请查看详细信息。", L"See the details for more information.") :
                                 reason.c_str(), TD_ERROR_ICON, details.empty() ?
                L"Exit code: " + std::to_wstring(run.exitCode) : details);
        return 1;
    }
    Message(lang.Text(L"操作完成", L"Operation complete"), success, TD_INFORMATION_ICON, details);
    return 0;
}
} // namespace

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    const Language lang{PRIMARYLANGID(GetUserDefaultLangID()) == LANG_CHINESE ||
                        PRIMARYLANGID(GetSystemDefaultUILanguage()) == LANG_CHINESE};
    const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    if (FAILED(com)) {
        Message(lang.Text(L"无法初始化安装程序", L"Could not initialize setup"),
                lang.Text(L"无法初始化 Windows 文件对话框。", L"The Windows file dialog is unavailable."),
                TD_ERROR_ICON);
        return 1;
    }
    const int result = Setup(lang);
    CoUninitialize();
    return result;
}
