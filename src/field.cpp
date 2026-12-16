#include "runtime.h"
#include "runtime_bus_bridge.h"
#include "gba_bus.h"
#include "gba_ppu.h"
#include "mod_runtime.h"
#include "runtime_arm.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>

namespace gbarecomp {
int white_score(unsigned, unsigned, unsigned*);
namespace {
using Byte = std::uint8_t;
using Word = std::uint16_t;
constexpr auto package = "mmbn3-blue.field";
constexpr unsigned ram_size = 0x40000;

unsigned half(const Byte* p) { return p[0] | (unsigned(p[1]) << 8); }
unsigned word(const Byte* p) { return half(p) | (half(p+2) << 16); }
int signed_half(const Byte* p) { return int(half(p) ^ 0x8000) - 0x8000; }

// The PET and the fade into combat still render the map. 080048CC
// switches the parent dispatcher to battle only after the fade.
bool field_active(const Byte* ram) {
    const auto mode = ram[0x1880];
    // Doorways and stairs use 0x10 until the map has faded out.
    return ram[0x97F8] == 4 && (mode == 8 || mode == 12 || mode == 16 || mode == 24) &&
           ram[0x1883] == 0;
}

struct Field {
    const Byte* layer[4]{};
    int width = 0, height = 0;
    int x = 0, y = 0;
    int left = 0, top = 0, right = 0, bottom = 0;
    bool menu = false;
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
    f.right = int(frame.extra_right);
    f.bottom = int(frame.extra_bottom);
    f.menu = ram[0x1880] == 24;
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

// Dialogue portraits and the text cursor can precede the PET and HP
// pieces in OAM. Identify the field HUD independently of sort order.
bool hud(Word a0, Word a1, Word a2) {
    return !field.menu && (a2 & 0xfc00) == 0xc400 && (a2 & 1023) >= 0x390 &&
           (a0 & 255) < 24 && (a1 & 511) < 64;
}

// OAM can only encode 9 x bits and 8 y bits. Retain the signed projection
// until the sorted sprite reaches the presenter, including across VBlank.
struct Anchor { unsigned address = 0; int y = 0; };
struct Piece { unsigned attr = 0, tile = 0; int x = 0, y = 0; };
std::array<Anchor,128> anchors{};
std::array<Piece,256> pieces{};
unsigned cursor = 0;
int unwrap_near(int center, unsigned raw, unsigned span) {
    return center + int((raw - unsigned(center) + span/2) & (span-1)) - int(span/2);
}
const Piece* find_piece(Word a0, Word a1, Word a2) {
    const unsigned attr = unsigned(a0) | (unsigned(a1)<<16);
    for (unsigned i=0; i<pieces.size(); ++i) {
        const auto& piece = pieces[(cursor-1-i) % pieces.size()];
        if (piece.tile == a2 && piece.attr == attr && a2) return &piece;
    }
    return nullptr;
}
int bounds(unsigned pc, unsigned value, unsigned* out) {
    if (pc >= 0x08000000) return white_score(pc, value, out);
    if (!field.ready || !enabled) return 0;
    switch (pc) {
    // 03006298 tests each component and also has a single-anchor path.
    case 0x03006326: case 0x03006362: *out = value + field.left; break;
    case 0x03006330: case 0x0300636C: *out = value + field.right; break;
    case 0x03006344: case 0x03006372: *out = value + field.top; break;
    case 0x0300634E: case 0x0300637C: *out = value + field.bottom; break;
    case 0x0300641C: {
        const auto sprite = g_cpu.R[5];
        anchors[(sprite>>3)%anchors.size()] = {sprite, int(g_cpu.R[6]+value)};
        return 0;
    }
    case 0x0300663E: {
        const auto sprite = g_cpu.R[9];
        const auto& anchor = anchors[(sprite>>3)%anchors.size()];
        if (sprite < 0x02000000 || sprite > 0x0203fff0 || anchor.address != sprite)
            return 0;
        auto* bus = active_bus();
        if (!bus || !field_active(bus->ewram_ptr())) return 0;
        const auto* object = bus->ewram_ptr() + (sprite-0x02000000);
        const unsigned attr = g_cpu.R[0];
        pieces[cursor++ % pieces.size()] = {attr, g_cpu.R[1] & 65535,
            unwrap_near(signed_half(object+12),attr>>16,512),
            unwrap_near(anchor.y,attr,256)};
        // 0802270C rejects depth outside the two 512-entry world lists.
        // Keep existing order in the center and clamp the added margins.
        const int depth = int(g_cpu.R[3] + value);
        *out = unsigned(std::clamp(depth,0,511)) - g_cpu.R[3];
        break;
    }
    default: return 0;
    }
    return 1;
}
int object_x(int, Word a0, Word a1, Word a2, int* x) {
    if (!field.ready) return 0;
    const int raw = a1 & 511;
    if (hud(a0,a1,a2)) *x = raw - field.left;
    else if (auto* part = find_piece(a0,a1,a2)) *x = part->x;
    else *x = raw < 376 ? raw : raw - 512;
    return 1;
}
int object_y(int, Word a0, Word a1, Word a2, int* y) {
    if (!field.ready || !(a2 & 1023)) return 0;
    const int raw = a0 & 255;
    if (hud(a0,a1,a2)) *y = raw - field.top;
    else if (auto* part = find_piece(a0,a1,a2)) *y = part->y;
    else *y = raw < 208 ? raw : raw - 256;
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
    if (g_runtime_thumb_alu_imm_override == bounds) g_runtime_thumb_alu_imm_override = nullptr;
    anchors = {};
    pieces = {};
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
    g_runtime_thumb_alu_imm_override = bounds;
    gba::g_ws_tilemap_provider = tile;
    gba::g_ws_obj_attr_x_provider = object_x;
    gba::g_ws_obj_attr_y_provider = object_y;
    gba::g_ws_authored_margin_layers = 1;
    gba::g_ws_pillarbox = !field.ready;
}
void update(const ExtendedViewFrameInfo* frame) {
    if (!enabled || !frame) return;
    static uint64_t epoch = 0;
    if (epoch != frame->state_epoch || !field.ready) {
        anchors = {};
        pieces = {};
        epoch = frame->state_epoch;
    }
    field = current_field(*frame);
    gba::g_ws_pillarbox = !field.ready;
}
void frame_request(RunOptions::PresentationRequest* request) {
    request->native_view = !field.ready;
    request->black_bars = request->native_view;
}
}

void install_blue_immediates() { g_runtime_thumb_alu_imm_override = bounds; }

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
