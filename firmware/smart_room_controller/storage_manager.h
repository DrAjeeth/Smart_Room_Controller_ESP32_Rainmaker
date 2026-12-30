#ifndef STORAGE_MANAGER_H
#define STORAGE_MANAGER_H

#include "app_state.h"
#include <Preferences.h>

class StorageManager {
public:
    void begin(AppState& state);
    void markDirty();
    void update(const AppState& state);

private:
    Preferences prefs_;
    AppState    lastSaved_{};
    bool        dirty_        = false;
    uint32_t    dirtySinceMs_ = 0;
};

#endif // STORAGE_MANAGER_H
