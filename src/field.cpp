#include "runtime.h"
#include "runtime_bus_bridge.h"
#include "gba_bus.h"
#include "gba_ppu.h"
#include "mod_runtime.h"

#include <cstdint>
#include <cstring>

namespace gbarecomp {
namespace {
using Byte = std::uint8_t;
using Word = std::uint16_t;
constexpr auto package = "mmbn3-blue.field";
constexpr unsigned ram_size = 0x40000;

unsigned half(const Byte* p) { return p[0] | (unsigned(p[1]) << 8); }
unsigned word(const Byte* p) { return half(p) | (half(p+2) << 16); }
int signed_half(const Byte* p) { return int(half(p) ^ 0x8000) - 0x8000; }

// Dispatch tables at 0800032C and 080046C4. The PET, cutscenes, jack-in,
// battle transition and chip grid must never use stale field geometry.
bool field_active(const Byte* ram) {
    return ram[0x97F8] == 4 && ram[0x1880] == 8 && ram[0x1883] == 0;
}

struct Field {
    const Byte* layer[4]{};
    int width = 0, height = 0;
    int x = 0, y = 0;
    int left = 0, top = 0;
    bool cyber = false;
    bool ready = false;
};
Field field;
bool enabled = false;

// The camera tracks signed world coordinates, while the hardware scroll
// only addresses a 32x32 ring. Unwrap the published scroll nearest the
// camera to keep sub-tile offsets and shakes aligned with the center.
int unwrap(int camera, unsigned scroll) {
    return camera + int((scroll - unsigned(camera) + 128u) & 255) - 128;
}

Field current_field(const ExtendedViewFrameInfo& frame) {
    Field f;
    auto* bus = active_bus();
    if (!enabled || !bus || !frame.io || frame.io_size < 32) return f;
    const auto* ram = bus->ewram_ptr();
    if (!field_active(ram) || (half(frame.io) & 0xC87) != 0xC00) return f;

    // 08022D70 reads three little-endian tile planes relative to the
    // decompressed map. 08022DB4 publishes all three outdoors and indoors.
    // 08022F44 publishes planes 2 and 3 over a repeating cyber backdrop.
    const auto* map = ram + 0xC700;
    const unsigned writer = word(map+24);
    f.cyber = writer == 0x08022F45;
    if (!f.cyber && writer != 0x08022DB5) return f;
    const unsigned base = word(map+12) - 0x02000000u;
    if (base > ram_size - 16 || (base & 3)) return f;
    const auto* source = ram + base;
    f.width = map[0];
    f.height = map[1];
    if (!f.width || !f.height || half(map) != half(source)) return f;
    const unsigned bytes = 2u * f.width * f.height;
    for (unsigned bg = f.cyber ? 2 : 1; bg <= 3; ++bg) {
        const unsigned offset = word(source + 4*bg);
        if (offset < 16 || (offset & 1) || offset > ram_size - base ||
            bytes > ram_size - base - offset) return f;
        f.layer[bg] = source + offset;
    }
    // 08022DEA centers the source at half the map minus 15x10 tiles.
    f.x = unwrap(signed_half(ram+0x8F54), half(frame.io+24)) + (f.width/2 - 15)*8;
    f.y = unwrap(signed_half(ram+0x8F56), half(frame.io+26)) + (f.height/2 - 10)*8;
    f.left = int(frame.extra_left);
    f.top = int(frame.extra_top);
    f.ready = true;
    return f;
}

int tile(int bg, int x, int y, Word* entry) {
    if (!field.ready || bg < 1 || bg > 3) return gba::kWsTilemapUnavailable;
    if (field.cyber && bg == 1) return gba::kWsTilemapKeepWrapped;
    x += field.x;
    y += field.y;
    // The game's own out-of-bounds branch at 08022DAE uses cell zero.
    const int cell = x < 0 || y < 0 || x >= field.width*8 || y >= field.height*8
        ? 0 : (y/8)*field.width + x/8;
    *entry = Word(half(field.layer[bg] + 2*cell));
    return gba::kWsTilemapReplace;
}

bool hud(int slot, Word attr) {
    return slot < 6 && (attr & 0xF000) == 0xC000 && (attr & 1023) >= 0x390;
}
int object_x(int slot, Word, Word a1, Word a2, int* x) {
    if (!field.ready) return 0;
    const int raw = a1 & 511;
    *x = hud(slot,a2) ? raw - field.left : (raw < 376 ? raw : raw - 512);
    return 1;
}
int object_y(int slot, Word a0, Word, Word a2, int* y) {
    if (!field.ready || !(a2 & 1023)) return 0;
    const int raw = a0 & 255;
    *y = hud(slot,a2) ? raw - field.top : (raw < 208 ? raw : raw - 256);
    return 1;
}

void activate() {
    const char* aspect = gba_mod_option_value(package, "widescreen", "aspect");
    enabled = aspect && std::strcmp(aspect,"fit") == 0;
    gba_mod_set_adaptive_view_enabled(enabled);
    gba_mod_set_view_width(enabled ? 284 : 0);
}
void reset() {
    enabled = false;
    field = {};
    if (gba::g_ws_tilemap_provider == tile) {
        gba::g_ws_tilemap_provider = nullptr;
        gba::g_ws_obj_attr_x_provider = nullptr;
        gba::g_ws_obj_attr_y_provider = nullptr;
        gba::g_ws_authored_margin_layers = 0;
        gba::g_ws_pillarbox = 0;
    }
    gba_mod_set_adaptive_view_enabled(0);
    gba_mod_set_view_width(0);
}
void install(std::uint32_t, std::uint32_t) {
    if (!enabled) return;
    gba::g_ws_tilemap_provider = tile;
    gba::g_ws_obj_attr_x_provider = object_x;
    gba::g_ws_obj_attr_y_provider = object_y;
    gba::g_ws_authored_margin_layers = 1;
    gba::g_ws_pillarbox = !field.ready;
}
void update(const ExtendedViewFrameInfo* frame) {
    if (!enabled || !frame) return;
    field = current_field(*frame);
    gba::g_ws_pillarbox = !field.ready;
}
void frame_request(RunOptions::PresentationRequest* request) {
    request->native_view = !field.ready;
    request->black_bars = request->native_view;
}
}

void configure_field_view(RunOptions& game) {
    gba_mod_register_reset_callback(reset);
    gba_mod_register_activation_plugin("mmbn3-blue.fit", activate);
    game.mod_owns_adaptive_view = true;
    game.max_view_width = game.max_resize_view_width = 569;
    game.max_resize_view_height = 854;
    game.resize_driven_view = game.freely_resizable_window = true;
    game.launcher_expose_adaptive_view = false;
    game.extended_view_init = install;
    game.extended_view_frame = update;
    game.presentation_request = frame_request;
}
} // namespace gbarecomp
