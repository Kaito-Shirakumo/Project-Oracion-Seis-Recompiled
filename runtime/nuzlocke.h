#pragma once
#include "rt.h"
#include <stdio.h>
#include <stdlib.h>
static const char *const k_ordem[24] = { "ABCD","ABDC","ACBD","ACDB","ADBC","ADCB","BACD","BADC","BCAD","BCDA","BDAC","BDCA",
                                         "CABD","CADB","CBAD","CBDA","CDAB","CDBA","DABC","DACB","DBAC","DBCA","DCAB","DCBA" };
static void pk6_cripto(uint8_t *d, const uint8_t *s, uint32_t ec) {   /* (cifrar = decifrar: xor com o mesmo fluxo) */
    int ini[2] = { 8, 0xE8 }, fim[2] = { 0xE8, 0x104 };
    memcpy(d, s, 8);
    for (int r = 0; r < 2; r++) {
        uint32_t seed = ec;
        for (int i = ini[r]; i < fim[r]; i += 2) {
            seed = seed * 0x41C64E6Du + 0x6073u;
            uint16_t v = (uint16_t)(s[i] | s[i + 1] << 8) ^ (uint16_t)(seed >> 16);
            d[i] = (uint8_t)v; d[i + 1] = (uint8_t)(v >> 8);
        }
    }
}
static int pk6_valido(const uint8_t *dec) {
    uint16_t ck = 0; for (int i = 8; i < 0xE8; i += 2) ck += (uint16_t)(dec[i] | dec[i + 1] << 8);
    return ck == (uint16_t)(dec[6] | dec[7] << 8);
}
static const uint8_t *pk6_bloco(const uint8_t *dec, char b) {   /* bloco A..D já decifrado */
    uint32_t ec = (uint32_t)dec[0] | dec[1] << 8 | dec[2] << 16 | (uint32_t)dec[3] << 24;
    const char *o = k_ordem[((ec >> 13) & 31) % 24];
    return dec + 8 + (strchr(o, b) - o) * 0x38;
}
/* uma equipe na memória: 6 vagas, cada uma com a parte principal (0xE8 bytes) e a de batalha (0x1C) cifradas */
typedef struct { uint32_t core[6], calc[6], cont; } NzEquipe;
static int nz_ler(const NzEquipe *e, int k, uint8_t *raw, uint8_t *dec) {
    memcpy(raw, g_mem + e->core[k], 0xE8); memcpy(raw + 0xE8, g_mem + e->calc[k], 0x1C);
    pk6_cripto(dec, raw, (uint32_t)raw[0] | (uint32_t)raw[1] << 8 | (uint32_t)raw[2] << 16 | (uint32_t)raw[3] << 24);
    return pk6_valido(dec);
}
static int nz_valida(uint32_t a) { return a >= 0x08000000u && a < 0x0C000000u - 0x200; }
/* a equipe viva: 6 ponteiros para os Pokémon (cada um aponta para a sua parte principal em +0x40 e a de batalha em
 * +0x198) e a contagem (um byte) em +0x18 */
static int nz_viva(uint32_t a, NzEquipe *e) {
    if (!nz_valida(a) || (a & 3)) return 0;
    uint32_t count = MEM8(a + 0x18);
    if (!count || count > 6) return 0;
    for (unsigned k = 0; k < count; ++k) {
        uint32_t p = MEM32(a + 4*k);
        if (!nz_valida(p) || MEM32(p) != 0x5de6ac) return 0;
        e->core[k] = MEM32(p+4);
        e->calc[k] = MEM32(p+8);
        if (!nz_valida(e->core[k]) || !nz_valida(e->calc[k])) return 0;
    }
    e->cont = a + 0x18;
    return 1;
}
/* ORAS SaveData contains the party, player status and storage blocks. The vtables
 * and relative offsets below are shared by the two supported retail images. */
static uint32_t nz_save;
static int nz_save_valid(uint32_t base) {
    return base >= 0x08000000 && base <= 0x0c000000 - 0x723b8 &&
        MEM32(base + 0x12b20) == 0x5e068c && MEM32(base + 0x129a0) == 0x5e0ae4 &&
        MEM32(base + 0x2f798) == 0x5e04cc;
}
/* GameSystem -> GameData -> SaveData and PokeParty. */
static uint32_t nz_game_data(void) {
    uint32_t system = MEM32(0x62f7c4);
    if (!nz_valida(system)) return 0;
    uint32_t data = MEM32(system + 0x1c);
    if (!nz_valida(data)) return 0;
    nz_save = MEM32(data);
    return nz_save_valid(nz_save) ? data : 0;
}
static int nz_player(NzEquipe *party) {
    uint32_t data = nz_game_data();
    return data && nz_viva(MEM32(data + 0x14), party);
}

typedef struct { uint32_t ec, pid, trainer; } NzId;
static NzId *nz_dead;
static size_t nz_count, nz_capacity;
static char nz_file[600];
static int nz_retired(const uint8_t *dec) {
    const uint8_t *a = pk6_bloco(dec, 'A');
    NzId id;
    memcpy(&id.ec, dec, 4);
    memcpy(&id.pid, a + 0x10, 4);
    memcpy(&id.trainer, a + 4, 4);
    for (size_t i = 0; i < nz_count; ++i)
        if (!memcmp(&id, &nz_dead[i], sizeof id)) return 1;
    return 0;
}

/* PC records have no current-HP field. A living boxed non-egg can battle on withdrawal. */
static int nz_empty_boxes(void) {
    uint8_t raw[0x104] = {0}, dec[0x104];
    for (int i = 0; i < 31 * 30; ++i) {
        uint32_t slot = nz_save + 0x2f79c + i * 0xe8;
        memcpy(raw, g_mem + slot, 0xe8);
        static const uint8_t vacant[0xe8] = {0};
        if (!memcmp(raw, vacant, sizeof vacant)) continue;
        pk6_cripto(dec, raw, MEM32(slot));
        if (!pk6_valido(dec) || dec[4] || dec[5]) return 0;
        const uint8_t *a = pk6_bloco(dec, 'A');
        unsigned species = a[0] | a[1] << 8;
        if (species > 721 || (!species && MEM32(slot))) return 0;
        if (species && !(pk6_bloco(dec, 'B')[0x37] & 0x40) && !nz_retired(dec)) return 0;
    }
    return 1;
}
static int nz_empty_party(const NzEquipe *party) {
    uint8_t raw[0x104], dec[0x104];
    int lost = 0;
    for (int i = 0; i < MEM8(party->cont); ++i) {
        if (!nz_ler(party, i, raw, dec)) return 0;
        if (pk6_bloco(dec, 'B')[0x37] & 0x40) continue;
        const uint8_t *a = pk6_bloco(dec, 'A');
        unsigned species = a[0] | a[1] << 8;
        if (!species || species > 721) return 0;
        if ((dec[0xf0] || dec[0xf1]) && !nz_retired(dec)) return 0;
        lost = 1;
    }
    return lost;
}
static int nz_empty_team_and_boxes(const NzEquipe *party) {
    return nz_empty_party(party) && nz_empty_boxes();
}
static int nz_reserve(void) {
    if (nz_count < nz_capacity) return 1;
    size_t cap = nz_capacity ? nz_capacity * 2 : 32;
    NzId *p = realloc(nz_dead, cap * sizeof *p);
    if (!p) return 0;
    nz_dead = p; nz_capacity = cap; return 1;
}
static void nz_load(uint32_t trainer) {
    char path[sizeof nz_file];
    const char *root = getenv("SAVE_DIR");
    snprintf(path, sizeof path, "%s/nuzlocke-%08x.dat", root ? root : "save", trainer);
    if (!strcmp(path, nz_file)) return;
    snprintf(nz_file, sizeof nz_file, "%s", path);
    nz_count = 0;
    FILE *f = fopen(path, "rb");
    if (f) {
        while (nz_reserve() && fread(&nz_dead[nz_count], sizeof(NzId), 1, f) == 1) nz_count++;
        fclose(f);
    }
}
static int nz_record(NzId id) {
    if (!nz_reserve()) return 0;
    FILE *f = fopen(nz_file, "ab");
    if (!f) return 0;
    int ok = fwrite(&id, sizeof id, 1, f) == 1;
    if (fclose(f) != 0 || !ok) return 0;
    nz_dead[nz_count++] = id;
    return 1;
}
static int nz_box(const NzEquipe *party, int k, int count, const uint8_t *raw) {
    if (count < 2) return 0; /* Keep the last member fainted so the guest can black out. */
    uint32_t boxes = nz_save + 0x2f79c;
    for (int i = 0; i < 31*30; i++) {
        uint8_t *slot = g_mem + boxes + i*0xe8;
        if (MEM32(boxes + i*0xe8)) continue;
        uint8_t empty[0x104] = {0}, decoded[0x104];
        memcpy(empty, slot, 0xe8);
        pk6_cripto(decoded, empty, 0);
        if (!pk6_valido(decoded) || decoded[8] || decoded[9]) continue;
        memcpy(slot, raw, 0xe8);
        for (int j = k; j+1 < count; j++) {
            memcpy(g_mem + party->core[j], g_mem + party->core[j+1], 0xe8);
            memcpy(g_mem + party->calc[j], g_mem + party->calc[j+1], 0x1c);
        }
        memcpy(g_mem + party->core[count-1], empty, 0xe8);
        MEM8(party->cont) = count-1;
        return 1;
    }
    return 0;
}
static void nz_update(int field) {
    NzEquipe party;
    if (!nz_player(&party)) return;
    nz_load(MEM32(nz_save + 0x129a8));
    int count = MEM8(party.cont);
    for (int k = count-1; k >= 0; k--) {
        uint8_t raw[0x104], dec[0x104];
        if (!nz_ler(&party,k,raw,dec) || (pk6_bloco(dec,'B')[0x37] & 0x40)) continue;
        const uint8_t *a = pk6_bloco(dec,'A');
        if (!(a[0] || a[1]) || (a[0] | a[1] << 8) > 721) continue;
        NzId id = { MEM32(party.core[k]), 0, 0 };
        memcpy(&id.pid, a+0x10, 4);
        memcpy(&id.trainer, a+4, 4);
        int dead = 0;
        for (size_t j = 0; j < nz_count; j++)
            if (!memcmp(&nz_dead[j], &id, sizeof id)) { dead = 1; break; }
        if (!dead && !dec[0xf0] && !dec[0xf1]) dead = nz_record(id);
        if (!dead) continue;
        if (dec[0xf0] || dec[0xf1]) {
            dec[0xf0] = dec[0xf1] = 0;
            pk6_cripto(raw, dec, id.ec);
            memcpy(g_mem + party.calc[k], raw+0xe8, 0x1c);
        }
        if (field && nz_box(&party,k,count,raw)) count--;
    }
}
