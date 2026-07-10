#include "pc/configfile.c"

struct PcDebug gPcDebug = { 0 };

struct Mods gLocalMods = { 0 };
char** gBanAddresses = NULL;
bool* gBanPerm = NULL;
u16 gBanCount = 0;
char** gModeratorAddresses = NULL;
bool* gModerator = NULL;
u16 gModeratorCount = 0;

void mods_enable(char* relativePath) {
    (void)relativePath;
}

void ban_list_add(char* address, bool perm) {
    (void)address;
    (void)perm;
}

void moderator_list_add(char* address, bool perm) {
    (void)address;
    (void)perm;
}

int dynos_pack_get_count(void) {
    return 0;
}

const char* dynos_pack_get_name(s32 index) {
    (void)index;
    return "";
}

bool dynos_pack_get_enabled(s32 index) {
    (void)index;
    return false;
}

void dynos_pack_set_enabled(s32 index, bool value) {
    (void)index;
    (void)value;
}

bool network_player_name_valid(char* buffer) {
    return buffer != NULL && buffer[0] != '\0';
}
