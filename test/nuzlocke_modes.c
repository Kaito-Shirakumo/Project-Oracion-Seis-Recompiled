/* Link with runtime/plat.c and run with SAVE_DIR pointing at an empty temporary directory. */
#include "../runtime/nuzlocke.h"
#include "../runtime/plat.h"
#include <assert.h>

uint32_t active_seed;
volatile int g_opt_nuzlocke = 1;
void (*g_ui_aviso)(const char *);
#include "../runtime/oras_rules.h"

static void put_mon(uint32_t param, uint32_t ec, uint16_t species, unsigned hp);

/* Use a cubic growth curve and the Balls pocket in this guest-call fixture. */
void call_indirect(Ctx *c, uint32_t addr) {
    if (addr == 0x168aac) c->r[0] = c->r[0] * c->r[0] * c->r[0];
    else if (addr == 0x400303c0) c->r[0] = c->r[1] == 4 ? 4 : 0;
    else if (addr == 0x11f438) {
        uint32_t obj = c->r[0];
        MEM32(obj) = 0x5de6ac;
        MEM32(obj + 4) = 0x0800d000;
        MEM32(obj + 8) = 0x0800d200;
        MEM32(0x5de6b0) = 0x3b58a8;
        put_mon(obj, 0x16543, c->r[2], 23);
    } else assert(addr == 0x1688f0 || addr == 0x3b58a8);
}

uint8_t *g_mem;

static void put_mon(uint32_t param, uint32_t ec, uint16_t species, unsigned hp) {
    uint8_t decoded[0x104] = {0}, raw[0x104];
    memcpy(decoded, &ec, 4);
    memcpy((uint8_t *)pk6_bloco(decoded,'A'), &species, 2);
    decoded[0xec] = 5;
    decoded[0xf0] = hp;
    memcpy(decoded+6, &species, 2);
    pk6_cripto(raw, decoded, ec);
    memcpy(g_mem + MEM32(param+4), raw, 0xe8);
    memcpy(g_mem + MEM32(param+8), raw+0xe8, 0x1c);
}

int main(void) {
    assert(getenv("SAVE_DIR"));
    g_mem = plat_reserve_guest_memory();
    assert(g_mem);
    uint32_t system = 0x08001000, data = 0x08002000;
    uint32_t party = 0x08003000, save = 0x08100000;
    MEM32(0x62f7c4) = system;
    MEM32(system+0x1c) = data;
    MEM32(data) = save;
    MEM32(data+0x14) = party;
    MEM32(save+0x12b20) = 0x5e068c;
    MEM32(save+0x129a0) = 0x5e0ae4;
    MEM32(save+0x129a8) = 1234;
    MEM32(save+0x2f798) = 0x5e04cc;
    for (int i = 0; i < 6; i++) {
        uint32_t mon = 0x08004000 + i*0x400;
        MEM32(party+4*i) = mon;
        MEM32(mon) = 0x5de6ac;
        MEM32(mon+4) = mon+0x40;
        MEM32(mon+8) = mon+0x180;
        put_mon(mon, i+1, 252+i, i ? 20 : 0);
    }
    MEM8(party+0x18) = 2;
    uint8_t empty[0x104] = {0}, encrypted[0x104];
    empty[0x20] = empty[6] = 4;
    pk6_cripto(encrypted, empty, 0);
    uint32_t pc = save+0x2f79c;
    memcpy(g_mem+pc, encrypted, 0xe8);
    nz_update(0);
    assert(nz_count == 1 && MEM8(party+0x18) == 2);
    nz_file[0] = 0; nz_count = 0;
    put_mon(MEM32(party),1,252,20);
    nz_update(0);
    NzEquipe team;
    uint8_t raw[0x104], dec[0x104];
    assert(nz_player(&team) && nz_ler(&team,0,raw,dec));
    assert(nz_count == 1 && dec[0xf0] == 0);
    nz_update(1);
    assert(MEM8(party+0x18) == 1 && MEM32(pc) == 1 && MEM32(team.core[0]) == 2);
    for (int i = 1; i < 31*30; ++i) memcpy(g_mem + pc + i*0xe8, encrypted, 0xe8);
    assert(!nz_empty_team_and_boxes(&team)); /* living party member */
    uint32_t last = pc + (31*30-1)*0xe8;
    memcpy(g_mem + last, g_mem + team.core[0], 0xe8);
    put_mon(MEM32(party), 3, 254, 0);
    nz_update(0);
    assert(!nz_empty_team_and_boxes(&team)); /* survivor in the very last box */
    memcpy(g_mem + last, encrypted, 0xe8);
    assert(nz_empty_team_and_boxes(&team));
    MEM8(last + 6) ^= 1;
    assert(!nz_empty_team_and_boxes(&team)); /* ambiguous storage blocks deletion */

    uint32_t proc = 0x08007000, setup = proc + 0x400, mon = proc + 0x800;
    MEM32(proc) = 0x401155ac;
    MEM32(proc + 0x38) = setup;
    MEM32(save + 0xef0) = 0x5e0bf8;
    MEM16(save + 0xef6) = 437;
    MEM32(mon) = MEM32(party);
    MEM8(setup) = 1;
    oras_battle_tick(proc);
    oras_battle_complete();
    assert(!(nz_zones[437/8] & (1u << (437%8))));
    MEM8(setup) = 0;
    oras_battle_tick(proc);
    assert(!oras_ball_locked(0));
    oras_battle_complete();
    assert(!(nz_zones[437/8] & (1u << (437%8)))); /* before the ball gift */
    uint32_t inventory = save + 0x2d4, foe = 0x0800a000;
    MEM32(inventory) = 0x5e09c4;
    MEM32(inventory+0xb94) = inventory+4;
    MEM32(inventory+0xba0) = inventory+0x974;
    Ctx gift = {0};
    gift.r[0] = inventory;
    gift.r[1] = 17;
    gift.r[2] = 10;
    MEM16(save + 0xef6) = 7;
    MEM32(save + 0x13140) = 0x5df40c;
    g_opt_nuzlocke = 0;
    oras_skip_oldale_tour();
    assert(story_work(0x7c) == 0);
    g_opt_nuzlocke = 1;
    oras_skip_oldale_tour();
    assert(story_work(0x7c) == 1);
    assert(!oras_starter_gift(&gift));
    assert(!MEM32(inventory+0x974));
    MEM16(save + 0xef6) = 437;
    assert(!oras_starter_gift(&gift)); /* ordinary insertion */
    gift.r[1] = 4;
    gift.r[2] = 3;
    MEM32(inventory+8) = (2u << 16) | 2; /* other ball types do not unlock */
    oras_field_kit();
    assert(!kit_ready && !oras_ball_count(inventory));
    assert(!oras_starter_gift(&gift));
    MEM32(inventory+4) = (3u << 16) | 4;
    oras_finish_ball_gift(inventory+4);
    assert(kit_ready);
    MEM16(save + 0xef6) = 437;
    assert(MEM32(inventory+4) == (30u << 16 | 4u) && MEM32(inventory + 0x974) == (15u << 16 | 17u));
    assert(MEM32(inventory + 0x978) == (999u << 16 | 50u));
    assert(oras_keep_candy(inventory, 50));
    MEM16(inventory+6) = 0;
    MEM16(inventory+0x976) = 4;
    oras_field_kit();
    assert(!oras_starter_gift(&gift));
    MEM16(inventory+6) = 2;
    oras_finish_ball_gift(inventory+4);
    assert(MEM16(inventory+6) == 2 && MEM16(inventory+0x976) == 4);
    kit_save = 0; /* reattach to a previously granted inventory */
    oras_field_kit();
    assert(kit_ready && MEM16(inventory+0x976) == 4);
    MEM32(inventory + 4) = 30u << 16 | 4u;
    MEM32(setup + 0x50) = foe;
    memcpy(g_mem + foe, g_mem + party, 0x1c);
    MEM32(foe) = MEM32(party + 8); /* independent opponent data */
    put_mon(MEM32(foe), 12, 252, 22); /* Treecko line already owned */
    oras_battle_tick(proc);
    oras_battle_complete();
    assert(!(nz_zones[437/8] & (1u << (437%8))));
    put_mon(MEM32(foe), 12, 700, 22);
    put_mon(MEM32(party + 12), 15, 134, 22);
    memcpy(g_mem + last, g_mem + MEM32(MEM32(party + 12) + 4), 0xe8);
    oras_battle_tick(proc);
    oras_battle_complete();
    assert(!(nz_zones[437/8] & (1u << (437%8)))); /* Vaporeon in box 31 */
    put_mon(MEM32(foe), 12, 721, 22);
    oras_battle_tick(proc);
    MEM16(inventory + 6) = 0; /* used the last ball in an eligible encounter */
    oras_battle_complete();
    nz_zone_file[0] = 0;
    oras_battle_tick(proc); /* same guest allocation, sidecar reloaded */
    assert(oras_ball_locked(0));
    assert(!oras_ball_locked(mon)); /* fixture PID and OT both zero */
    assert(nz_ler(&team, 0, raw, dec));
    uint8_t *a = (uint8_t *)pk6_bloco(dec, 'A');
    a[0x10] = 16;
    uint16_t checksum = 254 + 16;
    memcpy(dec + 6, &checksum, sizeof checksum);
    pk6_cripto(raw, dec, MEM32(team.core[0]));
    memcpy(g_mem + team.core[0], raw, 0xe8);
    assert(nz_ler(&team, 0, raw, dec) && oras_ball_locked(mon));
    Ctx bag = {0};
    uint32_t menu = proc + 0xc00, teams = proc + 0x1000;
    bag.r[4] = 4;
    bag.r[5] = menu;
    MEM32(menu + 8) = teams;
    MEM8(teams + 0x38) = 1;
    MEM32(teams + 0x20) = mon;
    MEM16(mon + 0x10) = 12;
    assert(oras_bag_locked(&bag));
    bag.r[4] = 17;
    assert(!oras_bag_locked(&bag));
    oras_battle_complete();
    MEM16(save + 0xef6)++;
    oras_battle_tick(proc);
    assert(!oras_ball_locked(mon));
    oras_battle_complete();
    assert(nz_zones[nz_zone/8] & (1u << (nz_zone%8))); /* zero balls after activation */

    Ctx wild = {0};
    wild.r[1] = setup;
    wild.r[13] = 0x08010000;
    active_seed = 123456;
    MEM8(setup) = 1;
    oras_wild_party(&wild);
    assert(wild_index == 0);
    MEM8(setup) = 0;
    oras_wild_party(&wild);
    unsigned first = oras_draw(active_seed, 0);
    assert(wild_index == 1 && previous_wild == first);
    NzEquipe enemy;
    assert(nz_viva(foe, &enemy) && nz_ler(&enemy, 0, raw, dec));
    assert(oras_species(dec) == first && dec[0xec] == 5);
    wild_file[0] = 0;
    oras_wild_party(&wild);
    assert(wild_index == 2 && previous_wild == oras_draw(active_seed + 0x9e3779b9u, first));
    assert(previous_wild != first && oras_draw(active_seed, first) != first);
    active_seed = 0;
    MEM32(save + 0x13140) = 0x5df40c;
    MEM32(save + 0x1beb4) = 0x5e076c;
    assert(oras_progress() == 5);
    Ctx xp = {0};
    xp.r[1] = teams;
    xp.r[2] = teams + 0x100;
    MEM8(teams + 24) = 1;
    MEM32(teams) = mon;
    MEM32(xp.r[2]) = 9999;
    g_opt_nuzlocke = 0;
    oras_cap_xp(&xp);
    assert(MEM32(xp.r[2]) == 125); /* works independently of Nuzlocke */
    const struct { unsigned offset, value, cap; } milestones[] = {
        {0x1bebc+0x300, 252, 9}, {0x13144+2*126, 1, 14}, {0x1bebc+0x320, 252, 16},
        {0x1bebc+0x328, 252, 17}, {0x13144+2*139, 2, 20}, {0x13144+2*142, 3, 21},
        {0x1bebc+0x338, 252, 27}, {0x1bebc+0x348, 252, 28}, {0x1bebc+0x358, 252, 30},
        {0x1bebc+0x360, 252, 33}, {0x13144+2*137, 2, 35}, {0x1bebc+0x378, 252, 39},
        {0x13144+2*185, 3, 45}, {0x1bebc+0x3a0, 252, 46}, {0x1bebc+0x3b0, 252, 48},
        {0x1bebc+0x3b8, 252, 59}, {0x1bebc+0x3c0, 252, 100}
    };
    for (unsigned i = 0; i < sizeof milestones / sizeof milestones[0]; ++i) {
        MEM16(save + milestones[i].offset) = milestones[i].value;
        assert(oras_progress() == (int)milestones[i].cap);
    }
    puts("Wild draws, starter kit, dupes, encounter persistence, retirement, wipe and level caps passed.");
    return 0;
}
