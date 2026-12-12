/* ORAS story work variables are written by the map scripts. The credits also
 * keep a persistent participant record for selected story victories. */
volatile int g_opt_level_cap, g_story_cap;
static unsigned oras_language = 2;
extern uint32_t active_seed;
static uint16_t story_work(unsigned index) { return MEM16(nz_save + 0x13144 + 2 * index); }
void oras_skip_oldale_tour(void) {
    /* Zone 7's trigger requires WK_SCENE_T102 (0x407c) == 0.
     * The clerk writes 1 after the walk and the ten-Potion gift. */
    const unsigned oldale_scene = 0x7c;
    if ((g_opt_nuzlocke || active_seed) && nz_game_data() && MEM32(nz_save + 0x13140) == 0x5df40c &&
        story_work(oldale_scene) == 0)
        MEM16(nz_save + 0x13144 + 2 * oldale_scene) = 1;
}
static int story_flag(unsigned index) { return MEM8(nz_save + 0x13434 + index / 8) & (1u << (index % 8)); }
static int story_record(unsigned offset) { return (MEM16(nz_save + 0x1beb8 + offset + 4) & 0x7ff) != 0; }
static int oras_progress(void) {
    NzEquipe party;
    if (!nz_player(&party) || MEM32(nz_save + 0x13140) != 0x5df40c ||
        MEM32(nz_save + 0x1beb4) != 0x5e076c) return 0;
    oras_language = MEM8(nz_save + 0x129d5);
    if (story_record(0x3c0)) return 100; /* Steven */
    if (story_record(0x3b8)) return 59;  /* Wally */
    if (story_record(0x3b0)) return 48;  /* Wallace */
    if (story_record(0x3a0) || story_flag(2905) || story_flag(2906)) return 46; /* Seafloor */
    if (story_work(185) >= 3 || story_work(186) >= 3 || story_record(0x388)) return 45; /* hideout */
    if (story_record(0x378)) return 39;  /* Winona */
    if (story_work(137) >= 2) return 35; /* Route 119 */
    if (story_record(0x360)) return 33;  /* Norman */
    if (story_record(0x358)) return 30;  /* Flannery */
    if (story_record(0x348)) return 28;  /* Mt. Chimney */
    if (story_record(0x338)) return 27;  /* Wattson */
    if (story_work(142) >= 3) return 21; /* Route 110 */
    if (story_work(139) >= 2) return 20; /* museum */
    if (story_record(0x328)) return 17;  /* Brawly */
    if (story_record(0x320)) return 16;  /* Roxanne */
    if (story_work(126) >= 1) return 14; /* Petalburg Woods */
    return story_record(0x300) ? 9 : 5;
}
const char *oras_cap_format(void) {
    static const char *const labels[] = { NULL, "  上限 Lv. %d", "  Cap: Lv. %d", "  Limite : N. %d",
        "  Limite: L. %d", "  Limit: Lv. %d", NULL, "  Límite: Nv. %d", "  상한: Lv. %d" };
    return oras_language < 9 && labels[oras_language] ? labels[oras_language] : labels[2];
}
static int oras_decode_battler(uint32_t mon, uint8_t *dec) {
    if (!nz_valida(mon)) return 0;
    uint32_t param = MEM32(mon);
    if (!nz_valida(param) || MEM32(param) != 0x5de6ac) return 0;
    NzEquipe refs = {0};
    refs.core[0] = MEM32(param + 4);
    refs.calc[0] = MEM32(param + 8);
    uint8_t raw[0x104];
    return nz_valida(refs.core[0]) && nz_valida(refs.calc[0]) && nz_ler(&refs, 0, raw, dec);
}
void oras_cap_xp(Ctx *c) {
    int cap = oras_progress();
    uint32_t team = c->r[1], awards = c->r[2];
    if (!cap || cap >= 100 || !nz_valida(team) || MEM8(team + 24) > 6) return;
    for (unsigned i = 0; i < MEM8(team + 24); ++i) {
        uint8_t dec[0x104];
        uint32_t *gain = mem32p(awards + 20 * i);
        if (!*gain || !oras_decode_battler(MEM32(team + 4*i), dec)) continue;
        const uint8_t *a = pk6_bloco(dec, 'A');
        uint32_t exp;
        memcpy(&exp, a + 8, 4);
        Ctx guest = *c;
        guest.r[0] = a[0] | a[1] << 8;
        guest.r[1] = a[0x15] >> 3;
        guest.tret = 0;
        /* Select the same species/form growth table used by the guest's level getter. */
        call_indirect(&guest, 0x1688f0);
        guest.r[0] = cap;
        call_indirect(&guest, 0x168aac);
        uint32_t room = guest.r[0] > exp ? guest.r[0] - exp : 0;
        if (*gain > room) *gain = room;
    }
}

#include "oras_families.h"

static uint32_t oras_mix(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    return x ^ (x >> 16);
}

unsigned oras_roll_species(void) {
    static uint32_t sequence;
    if (!sequence) sequence = active_seed ^ (uint32_t)plat_now_ns();
    sequence += 0x9e3779b9u;
    return 1 + oras_mix(sequence) % 721;
}

static unsigned oras_draw(uint32_t key, unsigned previous) {
    unsigned species = 1 + oras_mix(key) % 721;
    if (species == previous) {
        species = 1 + oras_mix(key ^ 0xa511e9b3u) % 720;
        if (species >= previous) ++species;
    }
    return species;
}

static unsigned oras_species(const uint8_t *dec) {
    const uint8_t *a = pk6_bloco(dec, 'A');
    return a[0] | a[1] << 8;
}

/* Construct a native party Pokémon so its level, moves, ability, localized
 * name and calculated stats all correspond to the newly drawn species. */
static int oras_replace(Ctx *c, const NzEquipe *party, int i, unsigned species) {
    uint8_t raw[0x104], old[0x104], mon[0x104];
    if (!nz_ler(party, i, raw, old) || old[0xec] < 1 || old[0xec] > 100) return 0;
    Ctx guest = *c;
    guest.tret = 0;
    guest.r[13] -= 0x20;
    uint32_t obj = guest.r[13] + 8;
    memset(g_mem + guest.r[13], 0, 0x20);
    guest.r[0] = obj;
    guest.r[1] = c->r[2]; /* battle heap */
    guest.r[2] = species;
    guest.r[3] = old[0xec];
    call_indirect(&guest, 0x11f438);
    NzEquipe fresh = {0};
    fresh.core[0] = MEM32(obj + 4);
    fresh.calc[0] = MEM32(obj + 8);
    int ok = nz_valida(fresh.core[0]) && nz_valida(fresh.calc[0]) &&
             nz_ler(&fresh, 0, raw, mon) && oras_species(mon) == species && mon[0xec] == old[0xec];
    if (ok) {
        uint8_t *a = (uint8_t *)pk6_bloco(mon, 'A');
        const uint8_t *original = pk6_bloco(old, 'A');
        memcpy(a + 2, original + 2, 6); /* held item and original trainer */
        memcpy(a + 0x10, original + 0x10, 4); /* preserve shiny status */
        memcpy((uint8_t *)pk6_bloco(mon, 'C'), pk6_bloco(old, 'C'), 0x38);
        memcpy((uint8_t *)pk6_bloco(mon, 'D'), pk6_bloco(old, 'D'), 0x38);
        uint16_t sum = 0;
        for (int j = 8; j < 0xe8; j += 2) sum += mon[j] | mon[j+1] << 8;
        memcpy(mon + 6, &sum, 2);
        pk6_cripto(raw, mon, MEM32(fresh.core[0]));
        memcpy(g_mem + party->core[i], raw, 0xe8);
        memcpy(g_mem + party->calc[i], raw + 0xe8, 0x1c);
    }
    guest.r[0] = obj;
    call_indirect(&guest, MEM32(MEM32(obj) + 4)); /* non-deleting destructor */
    return ok;
}

static char wild_file[640];
static uint32_t wild_index;
static uint16_t previous_wild;

static int oras_full_team(unsigned cls) {
    /* Brendan, May and Wally, including their later appearances. */
    if (cls == 127 || cls == 128 || cls == 192 || cls == 272 || cls == 278 || cls == 279) return 1;
    /* Team Aqua and Team Magma, including both grunt models and admins. */
    if (cls == 80 || cls == 137 || cls == 174 || cls == 175 ||
        (cls >= 178 && cls <= 183) || cls == 186 || cls == 187 || cls == 215 || cls == 216) return 1;
    return (cls >= 194 && cls <= 198) || (cls >= 200 && cls <= 207) ||
           (cls >= 273 && cls <= 277) || cls == 219;
}

static void oras_scale_trainer(Ctx *c, uint32_t party, uint32_t trainer, NzEquipe *enemy) {
    unsigned count = MEM8(enemy->cont);
    /* DllBattle's trainer import at 400a2a48 reads the class from +0x12. */
    unsigned cls = MEM16(trainer + 0x12);
    /* Retail trainers 1..6 (Route 103) are the only one-member teams
     * belonging to the original Brendan and May classes. */
    if (count == 6 || (count == 1 && (cls == 127 || cls == 128))) return;
    int boss = oras_full_team(cls);
    unsigned target = boss || count >= 3 ? 6 : count * 2;
    unsigned ace = 0, highest = 0;
    if (boss) {
        for (unsigned i = 0; i < count; ++i) {
            uint8_t raw[0x104], dec[0x104];
            if (nz_ler(enemy, i, raw, dec) && dec[0xec] > highest) {
                highest = dec[0xec];
                ace = i;
            }
        }
    }
    for (unsigned i = count; i < target; ++i) {
        Ctx guest = *c;
        guest.tret = 0;
        guest.r[0] = party;
        guest.r[1] = MEM32(party + 4 * (boss ? ace : i - count));
        call_indirect(&guest, 0x40030710); /* Native PokeParty append/copy. */
        if (MEM8(enemy->cont) != i + 1) break;
    }
}

void oras_wild_party(Ctx *c) {
    uint32_t setup = c->r[1];
    NzEquipe enemy;
    if ((!active_seed && !g_opt_nuzlocke) || !nz_valida(setup)) return;
    if (MEM8(setup) != 0) {
        uint32_t first = MEM32(setup + 0x50), second = MEM32(setup + 0x58);
        uint32_t opponents[] = {first, second};
        for (unsigned side = 0; side < 2; ++side) {
            if ((side && first == second) || !nz_viva(opponents[side], &enemy)) continue;
            /* Opponents occupy battle positions 1 and 3. The NPC trainer
             * records parallel the party pointers starting at setup + 0x6c. */
            uint32_t trainer = MEM32(setup + 0x70 + 8 * side);
            if (g_opt_nuzlocke && nz_valida(trainer))
                oras_scale_trainer(c, opponents[side], trainer, &enemy);
            if (!active_seed || !nz_viva(opponents[side], &enemy)) continue;
            for (unsigned i = 0; i < MEM8(enemy.cont); ++i)
                oras_replace(c, &enemy, i, oras_roll_species());
        }
        return;
    }
    if (!active_seed || !nz_viva(MEM32(setup + 0x50), &enemy)) return;
    uint32_t system = MEM32(0x62f7c4);
    if (!nz_valida(system)) return;
    uint32_t data = MEM32(system + 0x1c);
    if (!nz_valida(data) || !nz_save_valid(MEM32(data))) return;
    const char *root = getenv("SAVE_DIR");
    char path[sizeof wild_file];
    snprintf(path, sizeof path, "%s/wild-%08x-%08x.dat", root ? root : "save",
             MEM32(MEM32(data) + 0x129a8), active_seed);
    if (strcmp(path, wild_file)) {
        strcpy(wild_file, path);
        wild_index = 0;
        previous_wild = 0;
        FILE *f = fopen(path, "rb");
        if (f) {
            uint16_t last;
            while (fread(&last, sizeof last, 1, f) == 1) {
                ++wild_index;
                previous_wild = last;
            }
            fclose(f);
        }
    }
    uint32_t key = active_seed + 0x9e3779b9u * wild_index;
    for (unsigned i = 0; i < MEM8(enemy.cont); ++i) {
        unsigned species = oras_draw(key + i * 0x85ebca6bu, previous_wild);
        if (oras_replace(c, &enemy, i, species)) previous_wild = species;
    }
    ++wild_index;
    FILE *f = fopen(path, "ab");
    if (f) {
        int ok = fwrite(&previous_wild, sizeof previous_wild, 1, f) == 1;
        if (fclose(f) || !ok) perror(path);
    } else perror(path);
}

/* Find the existing stack or, for a grant, its first vacant pocket slot. */
static uint32_t oras_stack(uint32_t pocket, unsigned slots, unsigned item) {
    uint32_t empty = 0;
    for (unsigned i = 0; i < slots; ++i) {
        uint32_t slot = pocket + 4*i;
        if (MEM16(slot) == item) return slot;
        if (!empty && !MEM16(slot)) empty = slot;
    }
    return empty;
}

static void oras_kit_path(char path[640]) {
    const char *root = getenv("SAVE_DIR");
    snprintf(path, 640, "%s/starter-kit-%08x.dat", root ? root : "save", MEM32(nz_save + 0x129a8));
}

/* The native inventory constructor installs five pocket pointers. DllBag
 * groups balls separately in battle, but their saved stacks use Items. */
static uint32_t kit_save, kit_trainer, kit_candy;
static int kit_ready, saw_zero_balls;
static uint32_t pending_ball_bag;

/* DllField's PlayerGetZoneID (4038d958) follows the field singleton,
 * its +0x0c context, then the player's current location at +0x120. */
static int oras_player_zone(uint16_t *zone) {
    uint32_t field = MEM32(0x5f46fc);
    if (!nz_valida(field)) return 0;
    uint32_t context = MEM32(field + 0x0c);
    if (!nz_valida(context)) return 0;
    uint32_t player = MEM32(context + 0x1c);
    if (!nz_valida(player)) return 0;
    *zone = MEM16(player + 0x124);
    return 1;
}

static unsigned oras_ball_count(uint32_t bag) {
    uint32_t slot = oras_stack(bag+4, 400, 4);
    return slot && MEM16(slot) == 4 ? MEM16(slot+2) : 0;
}

static int oras_grant_kit(void) {
    uint32_t bag = nz_save + 0x2d4;
    if (MEM32(bag) != 0x5e09c4) return 0;
    uint32_t items = MEM32(bag+0xb94), medicine = MEM32(bag+0xba0);
    if (items != bag+4 || medicine != bag+0x974) return 0;
    uint32_t balls = oras_stack(items, 400, 4);
    uint32_t potion = oras_stack(medicine, 64, 17);
    if (!balls || !potion) return 0;
    uint16_t old_id = MEM16(potion);
    MEM16(potion) = 17;
    uint32_t candy = oras_stack(medicine, 64, 50);
    if (!candy) { MEM16(potion) = old_id; return 0; }

    char path[640];
    oras_kit_path(path);
    FILE *f = fopen(path, "wb");
    if (f) {
        if (fputc('2', f) == EOF) perror(path);
        if (fclose(f)) perror(path);
    } else perror(path);
    MEM32(balls) = (30u << 16) | 4;
    MEM32(potion) = (15u << 16) | 17;
    MEM32(candy) = (999u << 16) | 50;
    kit_candy = candy;
    kit_save = nz_save;
    kit_trainer = MEM32(nz_save+0x129a8);
    kit_ready = 1;
    return 1;
}

static void oras_field_kit(void) {
    if (!nz_game_data()) {
        kit_save = 0;
        kit_ready = saw_zero_balls = 0;
        return;
    }
    uint32_t bag = nz_save+0x2d4;
    uint32_t trainer = MEM32(nz_save+0x129a8);
    if (MEM32(bag) != 0x5e09c4 || MEM32(bag+0xb94) != bag+4 ||
        MEM32(bag+0xba0) != bag+0x974) return;
    if (kit_save != nz_save || kit_trainer != trainer) {
        kit_save = nz_save;
        kit_trainer = trainer;
        kit_ready = saw_zero_balls = 0;
        kit_candy = oras_stack(bag+0x974, 64, 50);
        if (kit_candy && MEM16(kit_candy) == 50) {
            char path[640];
            oras_kit_path(path);
            FILE *f = fopen(path, "rb");
            if (f) {
                kit_ready = fgetc(f) == '2';
                fclose(f);
            }
        }
    }
    if (kit_ready) {
        /* DllBag may commit a sorted copy of the pocket on close. */
        if (!kit_candy || MEM16(kit_candy) != 50)
            kit_candy = oras_stack(bag+0x974, 64, 50);
        if (kit_candy) MEM32(kit_candy) = (999u << 16) | 50;
        return;
    }
    if (!oras_ball_count(bag)) saw_zero_balls = 1;
    else if (saw_zero_balls && oras_grant_kit()) saw_zero_balls = 0;
}

int oras_starter_gift(Ctx *c) {
    unsigned item = c->r[1];
    pending_ball_bag = 0;
    if ((!active_seed && !g_opt_nuzlocke) || item != 4) return 0;
    oras_field_kit();
    uint32_t bag = kit_save + 0x2d4;
    if (!kit_save || c->r[0] != bag || kit_ready || !saw_zero_balls ||
        MEM32(bag+0xb94) != bag+4 || oras_ball_count(bag)) return 0;
    pending_ball_bag = bag;
    return 0;
}

void oras_finish_ball_gift(uint32_t slot) {
    if (pending_ball_bag && slot >= pending_ball_bag+4 && slot < pending_ball_bag+4+400*4 &&
        MEM16(slot) == 4 && MEM16(slot+2)) oras_field_kit();
    pending_ball_bag = 0;
}

int oras_keep_candy(uint32_t bag, unsigned item) {
    NzEquipe party;
    if (!kit_ready || (!active_seed && !g_opt_nuzlocke) || item != 50 || !nz_player(&party) ||
        bag != nz_save+0x2d4 || MEM32(bag) != 0x5e09c4 || MEM32(bag+0xba0) != bag+0x974) return 0;
    uint32_t candy = oras_stack(MEM32(bag+0xba0), 64, item);
    if (!candy || MEM16(candy) != item || !MEM16(candy+2)) return 0;
    MEM16(candy+2) = 999;
    return 1;
}

static int oras_new_family(const NzEquipe *party, uint32_t setup) {
    uint8_t raw[0x104] = {0}, dec[0x104], owned[722] = {0};
    NzEquipe enemy;
    if (!nz_viva(MEM32(setup + 0x50), &enemy)) return 0;
    for (unsigned i = 0; i < MEM8(party->cont); ++i) {
        if (!nz_ler(party, i, raw, dec)) continue;
        unsigned s = oras_species(dec);
        if (s <= 721 && !(pk6_bloco(dec, 'B')[0x37] & 0x40)) owned[oras_family[s]] = 1;
    }
    for (unsigned i = 0; i < 31*30; ++i) {
        uint32_t slot = nz_save + 0x2f79c + i*0xe8;
        memcpy(raw, g_mem + slot, 0xe8);
        pk6_cripto(dec, raw, MEM32(slot));
        if (!pk6_valido(dec) || (pk6_bloco(dec, 'B')[0x37] & 0x40)) continue;
        unsigned s = oras_species(dec);
        if (s <= 721) owned[oras_family[s]] = 1;
    }
    for (unsigned i = 0; i < MEM8(enemy.cont); ++i) {
        if (!nz_ler(&enemy, i, raw, dec)) continue;
        unsigned s = oras_species(dec);
        if (s && s <= 721 && !owned[oras_family[s]]) return 1;
    }
    return 0;
}

static char nz_zone_file[640];
static uint8_t nz_zones[65536/8];
static uint16_t nz_zone;
static uint32_t nz_proc;
static int nz_wild, nz_charge_zone;
static void nz_load_zones(void) {
    char path[sizeof nz_zone_file];
    snprintf(path, sizeof path, "%s.field-zones", nz_file);
    if (!strcmp(path, nz_zone_file)) return;
    strcpy(nz_zone_file, path);
    memset(nz_zones, 0, sizeof nz_zones);
    FILE *f = fopen(path, "rb");
    if (f) {
        uint16_t zone;
        while (fread(&zone, sizeof zone, 1, f) == 1) nz_zones[zone/8] |= 1u << (zone%8);
        fclose(f);
    }
}
void oras_battle_tick(uint32_t proc) {
    if (!nz_valida(proc) || MEM32(proc) != 0x401155ac) return;
    if (nz_proc == proc || MEM32(proc + 0x40) > 1) return;
    NzEquipe party;
    uint32_t setup = MEM32(proc + 0x38);
    if (!nz_valida(setup) || !nz_player(&party)) return;
    if (MEM8(setup) == 0 && !oras_player_zone(&nz_zone)) return;
    nz_proc = proc;
    nz_wild = MEM8(setup) == 0;
    if (!nz_wild) return;
    oras_language = MEM8(nz_save + 0x129d5);
    nz_load(MEM32(nz_save + 0x129a8));
    nz_load_zones();
    nz_charge_zone = !(nz_zones[nz_zone / 8] & (1u << (nz_zone % 8))) &&
                     kit_ready && oras_new_family(&party, setup);
}
void oras_battle_complete(void) {
    nz_proc = 0;
    int wild = nz_wild;
    nz_wild = 0;
    if (!g_opt_nuzlocke || !wild || !nz_charge_zone) return;
    uint8_t bit = 1u << (nz_zone % 8);
    if (nz_zones[nz_zone / 8] & bit) return;
    nz_zones[nz_zone / 8] |= bit;
    FILE *f = fopen(nz_zone_file, "ab");
    if (!f) { perror(nz_zone_file); return; }
    int ok = fwrite(&nz_zone, sizeof nz_zone, 1, f) == 1;
    if (fclose(f) != 0 || !ok) perror(nz_zone_file);
}
int oras_ball_locked(uint32_t target) {
    if (!g_opt_nuzlocke || !kit_ready || !nz_wild || !(nz_zones[nz_zone / 8] & (1u << (nz_zone % 8)))) return 0;
    uint8_t dec[0x104];
    if (oras_decode_battler(target, dec)) {
        const uint8_t *a = pk6_bloco(dec, 'A');
        uint32_t pid, ot;
        memcpy(&pid, a + 0x10, 4);
        memcpy(&ot, a + 4, 4);
        uint32_t value = pid ^ ot;
        if ((uint16_t)(value ^ (value >> 16)) < 16) return 0;
    }
    static const char *const msg[] = { NULL, "このエリアでの最初の遭遇は終了しました。ボールは使えません。",
        "First encounter used in this area. Poké Balls are locked.", "Première rencontre déjà terminée ici. Les Balls sont bloquées.",
        "Primo incontro già concluso in questa zona. Le Poké Ball sono bloccate.", "Erste Begegnung in diesem Gebiet verbraucht. Pokébälle sind gesperrt.",
        NULL, "Ya terminó el primer encuentro en esta zona. Las Poké Balls están bloqueadas.", "이 지역의 첫 만남은 끝났습니다. 볼을 사용할 수 없습니다." };
    if (g_ui_aviso) g_ui_aviso(oras_language < 9 && msg[oras_language] ? msg[oras_language] : msg[2]);
    return 1;
}

/* Bag confirmation, before the guest writes its item command or closes the bag.
 * The opposing battle party starts at +0x20 in the battle party table. */
int oras_bag_locked(Ctx *c) {
    if (!g_opt_nuzlocke || !kit_ready || !nz_wild || !(nz_zones[nz_zone / 8] & (1u << (nz_zone % 8))) ||
        !c->r[4] || c->r[0] == 6) return 0;
    Ctx guest = *c;
    guest.tret = 0;
    guest.r[0] = MEM32(0x4013918c + 0x5c);
    guest.r[1] = c->r[4];
    guest.r[2] = 16;
    call_indirect(&guest, 0x400303c0);
    if (guest.r[0] != 4) return 0; /* item pocket is not Balls */
    uint32_t teams = MEM32(c->r[5] + 8);
    if (nz_valida(teams) && MEM8(teams + 0x38) <= 6) {
        for (unsigned i = 0; i < MEM8(teams + 0x38); ++i) {
            uint32_t mon = MEM32(teams + 0x20 + 4*i);
            if (nz_valida(mon) && MEM16(mon + 0x10)) return oras_ball_locked(mon);
        }
    }
    return oras_ball_locked(0);
}
