#pragma once

namespace skviewmodel { struct Store; }

enum class ViewModelIoResult {
	None, Loaded, Missing, LoadFailed, Saved, SaveFailed
};

void ViewModelIoSetRoot(const wchar_t* root);

// The game thread posts one job and consumes its result before posting again.
void ViewModelIoQueueLoad();
void ViewModelIoQueueSave(const skviewmodel::Store& store);
ViewModelIoResult ViewModelIoTakeResult(skviewmodel::Store& store);

// Only the existing client worker touches files.
void ViewModelWorkerPump();
