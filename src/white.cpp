#include "runtime.h"
#include "runtime_arm.h"
#include "runtime_bus_bridge.h"
#include "gba_bus.h"
#include "mod_function_hooks.h"
#include "mod_runtime.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>

namespace gbarecomp {
void install_blue_immediates();
namespace {
using Byte = std::uint8_t;
constexpr char styles[] = "mmbn3-blue.styles";
constexpr char white[] = "mmbn3-blue.white-chips";
constexpr char events[] = "mmbn3-blue.event-chips";
constexpr char mist[] = "mmbn3-blue.mistman";
constexpr char field_hook[] = "mmbn3-blue.field-actions";
constexpr unsigned field_dispatch = 0x080046A4;
constexpr unsigned setup_battle = 0x0801469E;
constexpr unsigned battle_result = 0x0812C590;
constexpr unsigned npc = 0x087FFFC0;
constexpr unsigned formation = npc + 32;
enum Reward : unsigned { White = 1, Event = 2 };
struct Chip { unsigned id, code; Reward group; };
constexpr Chip chips[] = {
    {282,12,White}, {283,12,White}, {284,12,White}, {285,12,White},
    {304,26,White}, {305,21,White}, {306,23,White}, {307,18,White}, {308,24,White},
    {272,15,Event}, {312,23,Event},
};
bool earn = false;
bool resume_search = false;
unsigned enemy = 0, rewards = 0;

unsigned half(const Byte* p) { return p[0] | unsigned(p[1]) << 8; }
unsigned word(const Byte* p) { return half(p) | (half(p+2)<<16); }
void write_half(Byte* p, unsigned n) { p[0] = Byte(n); p[1] = Byte(n>>8); }
void write_word(Byte* p, unsigned n) { write_half(p,n); write_half(p+2,n>>16); }
bool choice(const char* package, const char* feature, const char* key, const char* value) {
    const char* v = gba_mod_option_value(package,feature,key);
    return v && std::strcmp(value,v) == 0;
}

// The pack uses internal IDs, even for the two versions' overlapping
// library numbers. The first code slot is the only one for these chips.
unsigned checksum(const Byte* ram) {
    unsigned sum = ram[0x1DC3];
    for (unsigned a=0x330; a<0x370; ++a) sum += ram[a];
    return (-sum)&65535;
}
void grant(Byte* ram) {
    if (half(ram+0x19B0) != checksum(ram)) return;
    unsigned order = half(ram+0x5760);
    for (auto chip : chips) {
        if (!(rewards & chip.group)) continue;
        const unsigned id = chip.id;
        // The game's collection bit persists even after trading a chip.
        if (ram[0x330 + id/8] & (128 >> (id%8))) continue;
        auto* entry = ram + 0x1F60 + 18*id;
        // A chip in the folder is already owned. Never grant it again.
        bool equipped = false;
        for (unsigned slot=0; slot<90; ++slot)
            if (half(ram+0x1410+4*slot) == id) equipped = true;
        if (*entry || equipped || half(entry+6) != 65535 || !order || order == 65535) continue;
        ram[0x330 + id/8] |= Byte(128 >> (id%8));
        *entry = 1;
        write_half(entry+6,order--);
    }
    if (order != half(ram+0x5760)) {
        write_half(ram+0x5760,order);
        write_half(ram+0x19B0,checksum(ram));
    }
}

// DNN's Rank 2 opponent uses the same actor and talk slot in both games.
// Flag 012F is set by the original V1 victory handler, not by meeting him.
bool followup(const Byte* ram) {
    return enemy && half(ram+0x1884)==0x078C && ram[0x1886]>=0x65 && (ram[0x55]&1);
}

bool training_ground(unsigned registered, unsigned mode) {
    const unsigned id = registered & 0x3F;
    return id>=0x29 && id<=0x2C && mode==1;
}

const char* check_save(const char* path, int confirmed) {
    resume_search = false;
    if (!path || !*path || mod_runtime_feature_enabled(styles,"styles")) return nullptr;
    std::ifstream save(std::filesystem::u8path(path),std::ios::binary|std::ios::ate);
    if (!save || save.tellg()!=32768) return nullptr;
    Byte progress[3]{};
    save.seekg(0x1894);
    if (!save.read(reinterpret_cast<char*>(progress),sizeof(progress)) ||
        !training_ground(progress[0],progress[2])) return nullptr;
    resume_search = confirmed != 0;
    return "This save is training Ground Style. With the mod off, Blue cannot finish "
           "that training. Continue to switch to finding another style the next time "
           "you save. Your current style, chips and story progress stay intact.\n\n"
           "A one-time .bak backup protects your original save. Cancel to turn Ground Style back on.";
}

void offer_mist(Byte* ram) {
    auto* scripts = ram + 0x37800;
    if (half(scripts+64)!=0x90E || half(scripts+72)!=0x9C6 ||
        word(scripts+0x94F)!=0xE7FF0E0D) return;
    // The US archive already contains the MistMan prompt (#32), but
    // its answers go through a version test. Use his yes/no replies.
    scripts[0x94F] = 36;
    scripts[0x950] = 34;
    // An existing BowlMan can still be idling after the first win.
    // Let his result conversation finish before handing over the spot.
    auto* script = ram + 0x4674;
    if (word(script)==0x0808FF68) write_word(script,npc+7);
}

int actions(unsigned pc, int, ArmCpuState* cpu) {
    auto* bus = active_bus();
    if (!bus) return 0;
    auto* ram = bus->ewram_ptr();
    auto* f = ram + 0x1880;
    if (ram[0x97F8]!=4) return 0;
    if (pc == field_dispatch) {
        if (f[0]!=8 || f[3] || f[9] || ram[0x9480]) return 0;
        // Blue can equip a registered Ground Style and use its chips.
        // Its stock training path clears Ground's counter at 08015EAC,
        // so a player training it could never earn another level. Keep
        // the style and resume the ordinary search for a new one.
        if (resume_search && !earn && training_ground(f[20],f[22])) {
            mod_runtime_request_save_backup();
            f[22]=0;
            resume_search = false;
        }
        if (rewards) grant(ram);
        if (followup(ram) && !(ram[0x5B]&8)) offer_mist(ram);
        return 0;
    }
    if (!followup(ram)) return 0;
    if (pc == battle_result) {
        // Never advance the original Alpha/Beta rematch flags. The first
        // rank is already won. Leave the original loss path intact.
        if (cpu->R[5]==0x02009DB0 && word(ram+0xF8CC)==formation &&
            ram[0x9DB4]>=17 && ram[0x9DB4]<=19) {
            ram[0x9DB4] = 17;
            auto* scripts = ram + 0x37800;
            if (half(scripts+86)==0xB22) write_half(scripts+44,0xB22);
        }
        return 0;
    }
    if (pc!=setup_battle || (cpu->R[14]&~1u)!=0x0812C298) return 0;
    const auto original = cpu->R[0];
    if (original!=0x0801A73C && original!=0x0801A748 && original!=0x0801A754) return 0;
    // Same battle setup as 0801469E, with only the formation substituted.
    write_word(ram+0xF8C8,Byte(cpu->R[1]) | (unsigned(Byte(cpu->R[2]))<<24));
    write_word(ram+0xF8CC,formation);
    write_word(f+44,0x0200F8C8);
    cpu->R[15] = cpu->R[14]&~1u;
    return 1;
}

ModRomDataResult prepare(Byte* rom, std::size_t size, const char** error) {
    using Result = ModRomDataResult;
    if (!enemy && !rewards) return Result::Unchanged;
    if (size!=0x800000 || std::memcmp(rom+0xAC,"A3XE",4) || rom[0xBC]) {
        *error = "White extras require US Blue revision 0.";
        return Result::Failed;
    }
    for (auto chip : chips) {
        const auto* record = rom + 0x11510 + chip.id*32;
        if (record[0] != chip.code || record[1] != 255) {
            *error = "Unexpected Blue chip record.";
            return Result::Failed;
        }
    }
    if (!enemy) return Result::Unchanged;
    // The three normal DNN lists share an actor. Leave the introductory
    // cutscene list alone. The original script remains the pre-win path.
    constexpr unsigned lists[] = {0x8FDF4,0x8FE04,0x8FE1C};
    for (auto pos : lists) {
        if (word(rom+pos)!=0x0808FF51) {
            *error = "Unexpected DNN opponent list.";
            return Result::Failed;
        }
    }
    auto* p = rom + (npc-0x08000000);
    if (!std::all_of(p,p+44,[](Byte b){return b==255;})) {
        *error = "The DNN encounter area is already in use.";
        return Result::Failed;
    }
    // If the first battle hasn't been won, branch to the original NPC.
    p[0]=5; write_half(p+1,0x12F); write_word(p+3,0x0808FF51);
    // Derive the pose, coordinates, facing and idle loop from Blue.
    std::copy_n(rom+0x8FF58,21,p+7);
    p[9]=32; p[11]=0x59;
    write_word(p+24,npc+21);
    for (auto pos : lists) write_word(rom+pos,npc);
    std::copy_n(rom+0x1A73C,12,p+32);
    p[36] = Byte(enemy);
    return Result::Prepared;
}
void reset() {
    earn = false;
    enemy = rewards = 0;
    // Imports and saves from a prior modded run also need the field check
    // when every optional feature is off.
    gba_mod_set_function_hook_enabled(field_hook,1);
}
void activate_styles() {
    earn = true;
    install_blue_immediates();
}
void activate_mist() {
    if (choice(mist,"mistman","boss","bowl")) return;
    enemy = choice(mist,"mistman","boss","alpha") ? 0xDD :
            choice(mist,"mistman","boss","beta") ? 0xDE : 0xDC;
    gba_mod_set_function_hook_enabled(mist,1);
}
void activate_white() { rewards |= White; }
void activate_events() { rewards |= Event; }
} // namespace

int white_score(unsigned pc, unsigned value, unsigned* out) {
    if (!earn || !active_bus()) return 0;
    const auto* ram = active_bus()->ewram_ptr();
    switch (pc) {
    case 0x08015E2A:
        // White weights terrain actions 18 and 19 at 70 each. Blue
        // records both counters but supplies a constant zero here.
        if (value) return 0;
        *out = 70u * (ram[0x3B332] + ram[0x3B333]);
        return 1;
    case 0x08015EAC: case 0x08015CE6:
        // Preserve the game's prior exclusions and advancement counter.
        if (value) return 0;
        *out = ram[0xE64];
        return 1;
    case 0x08015D0A:
        // Keep the native random tie-break among all eligible candidates.
        if (value!=4 || !ram[0xE64]) return 0;
        *out = 7;
        return 1;
    default: return 0;
    }
}

void configure_white(RunOptions& game) {
    game.native_save_warning = check_save;
    gba_mod_register_reset_callback(reset);
    gba_mod_register_function_entry_plugin(field_hook,field_dispatch,1,actions);
    gba_mod_register_function_entry_plugin(mist,setup_battle,1,actions);
    gba_mod_register_function_entry_plugin(mist,battle_result,1,actions);
    gba_mod_register_activation_plugin(styles,activate_styles);
    gba_mod_register_activation_plugin(white,activate_white);
    gba_mod_register_activation_plugin(events,activate_events);
    gba_mod_register_activation_plugin(mist,activate_mist);
    game.prepare_mod_rom_data = prepare;
}
} // namespace gbarecomp
