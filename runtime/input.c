/* Entrada: atualiza a memória compartilhada do HID (botões, direcional analógico e tela de toque)
 * a cada ~1/60 s, no layout que a biblioteca hid do jogo lê (3dbrew "HID Shared Memory"):
 *   +0x00 ticks do último reinício do índice, +0x08 anterior, +0x10 índice da última entrada,
 *   +0x1C estado atual, +0x28 8 entradas {estado, apertados, soltos, analógico x/y} de 16 bytes;
 *   toque em +0xA8: ticks, ticks anterior, índice (+0xB8), entrada bruta (+0xC0), 8 entradas (+0xC8).
 * Fontes de entrada: a janela (display.c, quando compilada com SDL) e um roteiro em TECLAS:
 *   TECLAS="300:A,310:-,400:DOWN,410:-,500:T160x120,505:T-"   (quadro:botões; "-" solta; T = toque)
 */
#include "kernel.h"
#include "plat.h"
#include "idioma_ui.h"
#include <stdio.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>

extern uint32_t g_hid_shmem_addr;
extern long g_gsp_frames;

volatile uint32_t g_buttons;              /* bits do 3DS: A=0 B=1 SELECT=2 START=3 DIR=4 ESQ=5 CIMA=6 BAIXO=7 R=8 L=9 X=10 Y=11 */
volatile int g_touch_down, g_touch_x, g_touch_y;
volatile int g_circle_x, g_circle_y;

static uint32_t g_prev_buttons; static int g_pad_index = 7, g_touch_index = 7;

static uint32_t parse_buttons(const char *s) {
    static const struct { const char *n; uint32_t bit; } k[] = {
        { "A", 0 }, { "B", 1 }, { "SELECT", 2 }, { "START", 3 }, { "RIGHT", 4 }, { "LEFT", 5 }, { "UP", 6 }, { "DOWN", 7 },
        { "R", 8 }, { "L", 9 }, { "X", 10 }, { "Y", 11 } };
    uint32_t b = 0; char tmp[64]; snprintf(tmp, sizeof tmp, "%s", s);
    for (char *t = strtok(tmp, "+"); t; t = strtok(NULL, "+"))
        for (unsigned i = 0; i < sizeof k / sizeof k[0]; i++) if (!strcmp(t, k[i].n)) b |= 1u << k[i].bit;
    return b;
}

/* aplica os eventos do roteiro TECLAS cujo quadro já chegou */
static void scripted_input(void) {
    static char *script; static char *cur; static int init;
    if (!init) { init = 1; const char *e = getenv("TECLAS"); if (e) { script = strdup(e); cur = script; } }
    while (cur && *cur) {
        char *comma = strchr(cur, ','); char item[80];
        size_t len = comma ? (size_t)(comma - cur) : strlen(cur);
        if (len >= sizeof item) len = sizeof item - 1;
        memcpy(item, cur, len); item[len] = 0;
        long frame = atol(item); char *what = strchr(item, ':');
        if (!what || g_gsp_frames < frame) break;
        what++;
        if (what[0] == 'T') {
            if (what[1] == '-') g_touch_down = 0;
            else { g_touch_down = 1; g_touch_x = atoi(what + 1); char *x = strchr(what, 'x'); g_touch_y = x ? atoi(x + 1) : 0; }
        } else if (what[0] == '-') g_buttons = 0;
        else g_buttons = parse_buttons(what);
        fprintf(stderr, "[input] quadro %ld: %s\n", g_gsp_frames, what);
        cur = comma ? comma + 1 : NULL;
    }
}

/* entrada ao vivo: se existir o arquivo teclas_agora.txt (ex.: "A" ou "DOWN+B" ou "-"), aplica e apaga */
static void live_input(void) {
    static int tick; if (++tick % 6) return;
    { FILE *m = fopen("memoria_agora.txt", "r");      /* depuração: retrato da memória do jogo (nome no arquivo) */
      if (m) { char nm[256] = {0}; if (!fgets(nm, sizeof nm, m)) nm[0] = 0; fclose(m); remove("memoria_agora.txt");
               nm[strcspn(nm, "\r\n")] = 0; if (!nm[0]) snprintf(nm, sizeof nm, "mem_%ld", g_gsp_frames);
               static const uint32_t rg[][2] = { { 0x00100000u, 0x00600000u }, { 0x08000000u, 0x04000000u } };
               char p2[300]; snprintf(p2, sizeof p2, "%s.bin", nm); FILE *o = fopen(p2, "wb");
               if (o) { for (int i = 0; i < 2; i++) fwrite(g_mem + rg[i][0], 1, rg[i][1], o); fclose(o); }
               fprintf(stderr, "[input] memória salva em %s (quadro %ld)\n", p2, g_gsp_frames); } }
    FILE *f = fopen("teclas_agora.txt", "r"); if (!f) return;
    char line[64] = {0}; if (!fgets(line, sizeof line, f)) line[0] = 0; fclose(f); remove("teclas_agora.txt");
    line[strcspn(line, "\r\n")] = 0;
    if (line[0] == 'T') {                          /* toque: T160x120 / T- */
        if (line[1] == '-') g_touch_down = 0;
        else { g_touch_down = 1; g_touch_x = atoi(line + 1); char *x = strchr(line, 'x'); g_touch_y = x ? atoi(x + 1) : 0; }
    } else if (line[0] == '-' || !line[0]) g_buttons = 0; else g_buttons = parse_buttons(line);
    fprintf(stderr, "[input] ao vivo, quadro %ld: %s\n", g_gsp_frames, line);
}

int ldr_loaded(const char *name);
int g_lang_select;

void shared_time_update(void);

volatile int g_opt_nuzlocke;
int g_ui_lang = -1;                                 /* idioma do programa (idioma_ui.h) */
void (*g_ui_aviso)(const char *msg);                 /* display_sdl.c: aviso na tela */

#include "nuzlocke.h"
#include "oras_rules.h"
/* Encrypted UTF-16 row fingerprints from the eight retail language banks
 * (Japanese has two scripts). Row numbers alone recur across archives. */
static const uint32_t message_rows[][6] = {
    {0x22009415u, 0x83760c0cu, 0x36494c01u, 0x994b73b2u, 0x6d6a18ccu, 0x1a8f69c9u},
    {0x22009415u, 0x83760c0cu, 0x4e4cc329u, 0x571e99a9u, 0x28ded524u, 0xc492bc95u},
    {0x4819cf16u, 0x05697880u, 0x9f595973u, 0xa584fb00u, 0xc54d3acdu, 0xb3ceacceu},
    {0x175ebc56u, 0x460bb01bu, 0x79924b59u, 0x9791770au, 0x3bed2388u, 0x3014a7e7u},
    {0x191fd76eu, 0x74c37b85u, 0xd5a502afu, 0xfa00b592u, 0x7fc34d82u, 0xd08f72d1u},
    {0xd6695f07u, 0x6473abdfu, 0x0d29720du, 0xd580c697u, 0xd98ad26au, 0xe2172762u},
    {0xf9734e4bu, 0xda3c9c97u, 0x32b19968u, 0x8bd1cb24u, 0x4926800cu, 0xbe9b6813u},
    {0xa71da0c1u, 0x58a20231u, 0x795032bcu, 0xa1fc3c1au, 0x585c2be6u, 0xbba311cau},
};

static void nz_game_over(void);

static int birch_dialog(Ctx *c, const NzEquipe *party) {
    uint8_t raw[0x104], dec[0x104];
    if (!nz_ler(party, 0, raw, dec) || !oras_species(dec)) return 0;
    /* Before nickname selection, the PK6 nickname field holds the game's
     * localized default species name, including gender signs and accents. */
    const uint8_t *name = pk6_bloco(dec, 'B');
    unsigned len = 0;
    while (len < 12 && (name[2*len] || name[2*len+1])) ++len;
    if (!len) return 0;
    unsigned units = c->r[2];
    uint16_t decoded[160], key = (c->r[3]+3)*0x2983u;
    for (unsigned j = 0; j < units; ++j) {
        decoded[j] = MEM16(c->r[1]+2*j) ^ key;
        key = (uint16_t)((key << 3) | (key >> 13));
    }
    while (units && !decoded[units-1]) --units;
    static const uint16_t species_var[] = {16, 2, 0x101, 1};
    uint32_t buf = MEM32(c->r[13]);
    if (!MEM8(buf+12) || units+len-4 >= MEM16(buf+8)) return 0;
    for (unsigned j = 0; j+4 <= units; ++j) {
        if (memcmp(decoded+j, species_var, sizeof species_var)) continue;
        uint32_t dest = MEM32(buf+4);
        memcpy(g_mem+dest, decoded, j*2);
        memcpy(g_mem+dest+j*2, name, len*2);
        memcpy(g_mem+dest+(j+len)*2, decoded+j+4, (units-j-4)*2);
        MEM16(buf+10) = units+len-4;
        MEM16(dest+2*(units+len-4)) = 0;
        return 1;
    }
    return 0;
}

/* BattleMain's party table, also used by the guest HP copy-back routine
 * at 40045378. Match each living field member to its own battle record:
 * nonparticipants and rental teams must never trigger deletion. */
static int battle_party_lost(uint32_t battle, const NzEquipe *party) {
    if (!nz_valida(battle)) return -1;
    unsigned side = MEM8(battle+0x815);
    if (side >= 4) return -1;
    uint32_t team = battle+0x42c+side*0x1c;
    unsigned count = MEM8(team+0x18);
    if (!count || count > 6) return -1;
    uint8_t raw[0x104], field[0x104], member[0x104];
    for (unsigned i = 0; i < MEM8(party->cont); ++i) {
        if (!nz_ler(party, i, raw, field) || !oras_species(field) || oras_species(field)>721) return 0;
        if ((pk6_bloco(field,'B')[0x37] & 0x40) || nz_retired(field)) continue;
        int matched = 0;
        for (unsigned j = 0; j < count; ++j) {
            uint32_t mon = MEM32(team+4*j);
            if (!oras_decode_battler(mon, member) || memcmp(field, member, 4)) continue;
            const uint8_t *a = pk6_bloco(field,'A'), *b = pk6_bloco(member,'A');
            if (memcmp(a+4,b+4,4) || memcmp(a+16,b+16,4)) continue;
            if (MEM16(mon+0x10)) return 0;
            matched = 1;
        }
        if (!matched && (field[0xf0] || field[0xf1])) return 0;
    }
    return 1;
}

void oras_defeat(uint32_t battle) {
    NzEquipe party;
    if (!nz_player(&party)) return;
    nz_load(MEM32(nz_save+0x129a8));
    int lost = battle_party_lost(battle, &party);
    if (lost < 0) lost = nz_empty_party(&party);
    if (lost && nz_empty_boxes())
        nz_game_over();
}

int oras_message(Ctx *c) {
    unsigned row = c->r[3], units = c->r[2], col;
    if (!units || units > 160) return 0;
    if (active_seed && (row == 7 || row == 8)) col = row-7;
    else if (g_opt_nuzlocke && (row == 56 || row == 59)) col = row == 56 ? 2 : 3;
    else if (g_opt_nuzlocke && (row == 2 || row == 3)) col = row+2;
    else return 0;
    uint32_t hash = 2166136261u;
    for (unsigned j = 0; j < units; ++j)
        hash = (hash ^ MEM16(c->r[1]+2*j))*16777619u;
    for (unsigned i = 0; i < sizeof message_rows / sizeof message_rows[0]; ++i) {
        if (hash != message_rows[i][col]) continue;
        if (col < 2) {
            NzEquipe party;
            return nz_player(&party) && birch_dialog(c, &party);
        }
        uint32_t battle = (col < 4 && nz_valida(nz_proc)) ? MEM32(nz_proc+0x3c) : 0;
        oras_defeat(battle);
        break;
    }
    return 0;
}

void (*g_ui_game_over)(const char *first, const char *last);

static void remove_run_file(const char *path) {
    if (remove(path) && errno != ENOENT) { perror(path); exit(1); }
}

static void nz_game_over(void) {
    static const char *const lines[][2] = {
        {NULL, NULL},
        {"手持ちにもボックスにも戦えるポケモンがいません。", "ナズロックは終了です。セーブデータを削除します……"},
        {"No battle-ready Pokémon remain in your party or PC boxes.", "This Nuzlocke run is over — deleting save file..."},
        {"Aucun Pokémon en état de combattre dans votre équipe ou vos Boîtes PC.", "Ce défi Nuzlocke est terminé. Effacement de la sauvegarde…"},
        {"Nessun Pokémon in grado di lottare in squadra o nei Box del PC.", "La sfida Nuzlocke è finita. Eliminazione del salvataggio…"},
        {"Weder im Team noch in einer Pokémon-Box ist ein kampffähiges Pokémon übrig.", "Dieser Nuzlocke-Run ist beendet — der Spielstand wird gelöscht..."},
        {NULL, NULL},
        {"No quedan Pokémon capaces de combatir en tu equipo ni en las Cajas del PC.", "El reto Nuzlocke ha terminado. Borrando la partida…"},
        {"지닌 포켓몬과 PC 박스에 싸울 수 있는 포켓몬이 없습니다.", "너즐록 도전이 끝났습니다. 저장 데이터를 삭제합니다…"}
    };
    unsigned lang = MEM8(nz_save+0x129d5);
    if (lang >= sizeof lines / sizeof lines[0] || !lines[lang][0]) lang = 2;
    if (g_ui_game_over) g_ui_game_over(lines[lang][0], lines[lang][1]);
    const char *root = getenv("SAVE_DIR");
    char path[640];
    snprintf(path, sizeof path, "%s/wipe.pending", root ? root : "save");
    FILE *marker = fopen(path, "ab");
    if (marker) fclose(marker);
    else perror(path);
    nz_load_zones();
    remove_run_file(nz_file);
    remove_run_file(nz_zone_file);
    oras_kit_path(path);
    remove_run_file(path);
    if (active_seed) {
        snprintf(path, sizeof path, "%s/wild-%08x-%08x.dat", root ? root : "save",
                 MEM32(nz_save+0x129a8), active_seed);
        remove_run_file(path);
    }
    fprintf(stderr, "[nuzlocke] Total wipe. Cold restarting.\n");
    exit(80);
}
void nuzlocke_fim_batalha(void) {
    if (g_opt_nuzlocke) {
        NzEquipe party;
        if (nz_player(&party)) {
            uint32_t trainer = MEM32(nz_save + 0x129a8);
            nz_load(trainer);
            if (nz_empty_team_and_boxes(&party)) nz_game_over();
        }
    }
    nz_proc = 0;
    nz_wild = 0;
}
void hid_update(void) {
    if ((active_seed || g_opt_nuzlocke) && ldr_loaded("DllField") && !ldr_loaded("DllBattle")) {
        oras_skip_oldale_tour();
        oras_field_kit();
    }
    g_story_cap = g_opt_level_cap ? oras_progress() : 0;
    if (g_opt_nuzlocke) {
        int battle = ldr_loaded("DllBattle");
        int field = ldr_loaded("DllField") && !battle && !ldr_loaded("DllBox");
        if (battle) nz_update(0);
        else if (field) nz_update(1);
    }
    { static uint64_t last; uint64_t t = k_now_ns(); if (t - last > 60000000000ull) { last = t; shared_time_update(); } }   /* relógio do PC, 1x por minuto */
    scripted_input();
    live_input();
    g_lang_select = ldr_loaded("DllLangSelect");
    uint32_t m = g_hid_shmem_addr;
    if (!m) return;
    uint64_t ticks = k_now_ns() / 1000 * 268111856ull / 1000000ull;
    /* ---- botões */
    uint32_t b = g_buttons | g_host_buttons;         /* roteiro + teclado/controle */
    int cx = g_circle_x + g_host_circle_x, cy = g_circle_y + g_host_circle_y;
    if (cx > 156) cx = 156; if (cx < -156) cx = -156; if (cy > 156) cy = 156; if (cy < -156) cy = -156;
    int touch = g_touch_down || g_host_touch;
    int tx = g_host_touch ? g_host_touch_x : g_touch_x, ty = g_host_touch ? g_host_touch_y : g_touch_y;
    if (cx > 40) b |= 1u << 28; if (cx < -40) b |= 1u << 29; if (cy > 40) b |= 1u << 30; if (cy < -40) b |= 1u << 31;
    g_pad_index = (g_pad_index + 1) & 7;
    if (g_pad_index == 0) { MEM32(m + 0x08) = MEM32(m); MEM32(m + 0x0C) = MEM32(m + 4); MEM32(m) = (uint32_t)ticks; MEM32(m + 4) = (uint32_t)(ticks >> 32); }
    uint32_t e = m + 0x28 + g_pad_index * 16;
    MEM32(e) = b; MEM32(e + 4) = b & ~g_prev_buttons; MEM32(e + 8) = g_prev_buttons & ~b;
    MEM16(e + 12) = (uint16_t)(int16_t)cx; MEM16(e + 14) = (uint16_t)(int16_t)cy;
    MEM32(m + 0x1C) = b;
    MEM32(m + 0x10) = (uint32_t)g_pad_index;
    g_prev_buttons = b;
    /* ---- toque (coordenadas da tela de baixo, 320x240) */
    uint32_t t = m + 0xA8;
    g_touch_index = (g_touch_index + 1) & 7;
    if (g_touch_index == 0) { MEM32(t + 8) = MEM32(t); MEM32(t + 0xC) = MEM32(t + 4); MEM32(t) = (uint32_t)ticks; MEM32(t + 4) = (uint32_t)(ticks >> 32); }
    uint32_t te = t + 0x20 + g_touch_index * 8;
    MEM16(te) = (uint16_t)(touch ? tx : 0); MEM16(te + 2) = (uint16_t)(touch ? ty : 0);
    MEM32(te + 4) = touch ? 1 : 0;
    MEM32(t + 0x10) = (uint32_t)g_touch_index;
    MEM16(t + 0x18) = MEM16(te); MEM16(t + 0x1A) = MEM16(te + 2); MEM32(t + 0x1C) = MEM32(te + 4);
}
