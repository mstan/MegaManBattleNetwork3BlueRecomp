#include "game_entry.h"

namespace gbarecomp {
void configure_field_view(RunOptions&);
namespace {
void configure_blue(RunOptions& game, bool) {
    game.builtin_game_name = "Mega Man Battle Network 3 Blue";
    game.builtin_rom_sha1 = "3d21905b6e860d39a00ba643779776de4c73c411";
    game.builtin_rom_crc32 = 0xc0c780f9u;
    game.bios_free_supported = true;
    game.enable_rom_archives = true;
    game.mod_game_id = "mmbn3-blue-us";
    game.launcher_region = "USA";
    game.launcher_native_save_bytes = 32768;
    game.launcher_expose_widescreen = false;
    configure_field_view(game);
}
}

GameEntry game_entry() {
    return {configure_blue};
}
} // namespace gbarecomp
