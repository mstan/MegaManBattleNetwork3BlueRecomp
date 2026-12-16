#include "game_entry.h"

namespace gbarecomp {
void configure_field_view(RunOptions&);
void configure_white(RunOptions&);
namespace {
// US revision 0 dispatch at 080002F6 and 080046A4. Only the interactive
// field substate can share positions. The high byte changes on jack-in and
// scripted transitions even while the field dispatcher is still running.
std::uint32_t field_scene(const std::uint8_t* ram) {
    const auto* field = ram + 0x1880;
    if (ram[0x97F8] != 4 || field[0] != 8 || field[3])
        return 0;
    return 0x10000u | (unsigned(field[4]) << 8) | field[5];
}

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
    configure_white(game);
    game.motion_scene = field_scene;
    game.motion_backgrounds = 0xE; // BG0 holds fixed text and interface tiles.
}
}

GameEntry game_entry() {
    return {configure_blue};
}
} // namespace gbarecomp
