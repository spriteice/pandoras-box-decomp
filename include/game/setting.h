#ifndef GAME_SETTING_H
#define GAME_SETTING_H

// Named values that can be changed while the game runs, in groups with a path.
// Probably a debug menu.
struct Setting;
struct SettingGroup;

extern "C" {
// Add an entry to the group at this path.
void func_0017D948(Setting *setting, const char *path);
// Both return the entry they make for the value.
Setting *func_0017DB30(const char *path, const char *name, float *value);
Setting *func_0017DDB0(const char *path, const char *name, int *value);
void func_0017E0A8(const char *path, const char *name, int *value);
// Does nothing.
void func_0017E528(const char *path);
// Find or create the group at this path and restore the previous group.
SettingGroup *func_0017E6E0(const char *path);
// The same as func_0017D948 with the path first. Restores the previous group.
void func_0017E708(const char *path, Setting *setting);
}

#endif
