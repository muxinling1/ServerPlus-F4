#include "view/skeeto_viewmodel_io.h"

#include "shared/skeeto_bootstrap_common.h"
#include "view/skeeto_skviewmodel.h"
#include "view/skeeto_viewmodel_profile_codec.h"

#include <atomic>

namespace skviewmodelio {
static constexpr DWORD kFileLimit = static_cast<DWORD>(skviewmodel::kProfileFileLimit);
static char g_fileBuffer[kFileLimit + 1];
static ViewModelIoResult Load(const wchar_t* path, skviewmodel::Store* out) {
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        const DWORD error = GetLastError();
        return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND ? ViewModelIoResult::Missing : ViewModelIoResult::LoadFailed;
    }
    LARGE_INTEGER size{}; DWORD read = 0;
    const bool ok = GetFileSizeEx(file, &size) && size.QuadPart >= 0 && size.QuadPart <= kFileLimit
        && ReadFile(file, g_fileBuffer, static_cast<DWORD>(size.QuadPart), &read, nullptr)
        && read == static_cast<DWORD>(size.QuadPart);
    CloseHandle(file);
    if (!ok) return ViewModelIoResult::LoadFailed;
    g_fileBuffer[read] = 0;
    return skviewmodel::Parse(g_fileBuffer, read, out) ? ViewModelIoResult::Loaded : ViewModelIoResult::LoadFailed;
}
static bool EnsureDirectory(const wchar_t* path) {
    if (CreateDirectoryW(path, nullptr)) return true;
    if (GetLastError() != ERROR_ALREADY_EXISTS) return false;
    const DWORD attrs = GetFileAttributesW(path);
    return attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0;
}
static bool Save(const wchar_t* path, const skviewmodel::Store& store) {
    const size_t length = skviewmodel::Format(store, g_fileBuffer, sizeof(g_fileBuffer));
    if (!length || length > kFileLimit) return false;
    wchar_t parent[1024], temporary[1024];
    const size_t pathLength = std::wcslen(path);
    if (pathLength + 5 > _countof(temporary)) return false;
    std::memcpy(temporary, path, pathLength * sizeof(wchar_t));
    std::memcpy(temporary + pathLength, L".tmp", 5 * sizeof(wchar_t));
    std::memcpy(parent, path, (pathLength + 1) * sizeof(wchar_t));
    wchar_t* filename = std::wcsrchr(parent, L'\\');
    if (!filename) return false;
    *filename = 0;
    wchar_t* folder = std::wcsrchr(parent, L'\\');
    if (!folder) return false;
    *folder = 0;
    if (!EnsureDirectory(parent)) return false;
    *folder = L'\\';
    if (!EnsureDirectory(parent)) return false;
    HANDLE file = CreateFileW(temporary, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    bool ok = WriteFile(file, g_fileBuffer, static_cast<DWORD>(length), &written, nullptr)
        && written == length && FlushFileBuffers(file);
    if (!CloseHandle(file)) ok = false;
    if (ok) ok = MoveFileExW(temporary, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
    if (!ok) DeleteFileW(temporary);
    return ok;
}
}

enum class ViewModelIoJob { None, Load, Save };
static std::atomic<ViewModelIoJob> g_vmIoJob{ViewModelIoJob::None};
static std::atomic<ViewModelIoResult> g_vmIoResult{ViewModelIoResult::None};
static skviewmodel::Store g_vmIoStore{};
static wchar_t g_vmIoPath[SKT_PATH_CAP]{};

void ViewModelIoSetRoot(const wchar_t* root) {
	SktJoinPath(root, L"left4dead2\\skeeto\\viewmodel\\profiles.ini", g_vmIoPath);
}

void ViewModelIoQueueLoad() {
	g_vmIoJob.store(ViewModelIoJob::Load, std::memory_order_release);
}

void ViewModelIoQueueSave(const skviewmodel::Store& store) {
	g_vmIoStore = store;
	g_vmIoJob.store(ViewModelIoJob::Save, std::memory_order_release);
}

ViewModelIoResult ViewModelIoTakeResult(skviewmodel::Store& store) {
	const auto result = g_vmIoResult.exchange(ViewModelIoResult::None, std::memory_order_acquire);
	if (result == ViewModelIoResult::Loaded || result == ViewModelIoResult::Missing)
		store = g_vmIoStore;
	return result;
}

void ViewModelWorkerPump() {
	const auto job = g_vmIoJob.exchange(ViewModelIoJob::None, std::memory_order_acquire);
	if (job == ViewModelIoJob::None) return;

	ViewModelIoResult result;
	if (job == ViewModelIoJob::Load) {
		result = g_vmIoPath[0] ? skviewmodelio::Load(g_vmIoPath, &g_vmIoStore) : ViewModelIoResult::LoadFailed;
		if (result == ViewModelIoResult::Missing) g_vmIoStore = {};
	} else {
		result = g_vmIoPath[0] && skviewmodelio::Save(g_vmIoPath, g_vmIoStore)
			? ViewModelIoResult::Saved : ViewModelIoResult::SaveFailed;
	}
	g_vmIoResult.store(result, std::memory_order_release);
}
