// pixmob_protocol.h — encodeur du protocole IR PixMob (C++ pur, sans dépendance ESPHome)
//
// Spécification : jamesw343/PixMob_IR, docs/ir_protocol.md (firmware extrait d'un NY8A054E).
// Testé par l'auteur sur X2 PALM v2.6r1 (firmware 0x08), la carte des X2 « Gen 3 ».
//
// Trame : 6 ou 9 octets. [0] = 0x80 (non encodé), [1] = checksum, [2..] = octets 6 bits
// passés dans une table 6b→8b. Émission LSB d'abord, bit à 1 = porteuse 38 kHz,
// créneaux d'environ 694 µs, zéros de tête et de queue supprimés.
#pragma once

#include <cstdint>
#include <cstdlib>
#include <vector>

namespace pixmob {

#ifndef PIXMOB_BIT_US
#define PIXMOB_BIT_US 694
#endif

static constexpr uint8_t ENC[64] = {
    0x21, 0x32, 0x54, 0x65, 0xa9, 0x9a, 0x6d, 0x29,  //
    0x56, 0x92, 0xa1, 0xb4, 0xb2, 0x84, 0x66, 0x2a,  //
    0x4c, 0x6a, 0xa6, 0x95, 0x62, 0x51, 0x42, 0x24,  //
    0x35, 0x46, 0x8a, 0xac, 0x8c, 0x6c, 0x2c, 0x4a,  //
    0x59, 0x86, 0xa4, 0xa2, 0x91, 0x64, 0x55, 0x44,  //
    0x22, 0x31, 0xb1, 0x52, 0x85, 0x96, 0xa5, 0x69,  //
    0x5a, 0x2d, 0x4d, 0x89, 0x45, 0x34, 0x61, 0x25,  //
    0x36, 0xad, 0x94, 0xaa, 0x8d, 0x49, 0x99, 0x26,  //
};

// Clés 3 bits des durées attack / sustain / release (ms) : 0, 32, 96, 192, 480, 960, 2400, 3840
enum Time : uint8_t { T0 = 0, T32, T96, T192, T480, T960, T2400, T3840 };

inline uint8_t time_key(uint32_t ms) {
  static constexpr uint16_t T[8] = {0, 32, 96, 192, 480, 960, 2400, 3840};
  uint8_t best = 0;
  uint32_t best_d = UINT32_MAX;
  for (uint8_t i = 0; i < 8; i++) {
    uint32_t d = ms > T[i] ? ms - T[i] : T[i] - ms;
    if (d < best_d) {
      best_d = d;
      best = i;
    }
  }
  return best;
}

// Probabilité d'exécution (%) : 100, 88, 67, 50, 32, 16, 10, 4
inline uint8_t chance_key(uint8_t pct) {
  static constexpr uint8_t P[8] = {100, 88, 67, 50, 32, 16, 10, 4};
  uint8_t best = 0;
  int best_d = 1000;
  for (uint8_t i = 0; i < 8; i++) {
    int d = std::abs(int(pct) - int(P[i]));
    if (d < best_d) {
      best_d = d;
      best = i;
    }
  }
  return best;
}

using Command = std::vector<uint8_t>;  // octets décodés ; [1] est calculé à l'encodage

inline uint8_t header(uint8_t type, bool on_start, bool gst_enable) {
  return uint8_t((gst_enable ? 0x10 : 0) | ((type & 0x7) << 1) | (on_start ? 1 : 0));
}

// ---- Commandes couleur (type 000) -------------------------------------------------------

// Flash bref d'une couleur, sans paramètres (6 octets).
inline Command single_color(uint8_t r, uint8_t g, uint8_t b) {
  return {0x80, 0, header(0, false, false), uint8_t(g >> 2), uint8_t(r >> 2), uint8_t(b >> 2)};
}

// Couleur avec enveloppe, probabilité et groupe (9 octets).
// release = T0 : la couleur devient la couleur de fond et reste allumée
// (jusqu'à la mise en veille du bracelet après ~60 s sans commande).
inline Command single_color_ext(uint8_t r, uint8_t g, uint8_t b, uint8_t attack, uint8_t sustain,
                                uint8_t release, uint8_t chance = 0, uint8_t group = 0,
                                bool repeat = false) {
  return {0x80,
          0,
          header(0, false, false),
          uint8_t(g >> 2),
          uint8_t(r >> 2),
          uint8_t(b >> 2),
          uint8_t(((attack & 7) << 3) | (chance & 7)),
          uint8_t(((release & 7) << 3) | (sustain & 7)),
          uint8_t((repeat ? 0x20 : 0) | (group & 0x1F))};
}

// ---- Commandes d'action (type 111, on_start = 1, octet 7 = identifiant d'action) -------------

inline Command action(uint8_t action_id, uint8_t restrict_group) {
  Command c(9, 0);
  c[0] = 0x80;
  c[2] = header(0x7, true, false);
  c[7] = action_id & 0x3F;
  c[8] = restrict_group & 0x1F;
  return c;
}

// Couleur 12 bits compactée, affichée en accusé de réception (sauf si skip_display).
inline void pack_rgb12(Command &c, uint8_t r, uint8_t g, uint8_t b) {
  c[3] = uint8_t((((r >> 4) & 0x3) << 4) | ((g >> 4) & 0xF));
  c[4] = uint8_t((((b >> 4) & 0xF) << 2) | ((r >> 6) & 0x3));
}

// Action 1 — sélectionne l'emplacement de groupe actif (0..7) et recharge l'ID depuis l'EEPROM.
inline Command set_group_sel(uint8_t sel, uint8_t r = 0, uint8_t g = 0, uint8_t b = 0,
                             bool skip_display = true, uint8_t restrict_group = 0) {
  Command c = action(1, restrict_group);
  pack_rgb12(c, r, g, b);
  c[5] = sel & 0x7;
  c[6] = skip_display ? 0x20 : 0;
  return c;
}

// Action 2 — écrit un ID de groupe (1..31) dans l'emplacement sel (0..7) de l'EEPROM.
// Le firmware ignore new_id = 0 et ne recharge pas l'ID actif : enchaîner set_group_sel().
inline Command set_group_id(uint8_t sel, uint8_t new_id, uint8_t r = 0, uint8_t g = 0, uint8_t b = 0,
                            bool skip_display = true, uint8_t restrict_group = 0) {
  Command c = action(2, restrict_group);
  pack_rgb12(c, r, g, b);
  c[5] = sel & 0x7;
  c[6] = uint8_t((skip_display ? 0x20 : 0) | (new_id & 0x1F));
  return c;
}

// Action 12 — n'affiche la couleur que si le firmware du bracelet vaut `version`.
inline Command ident_firmware(uint8_t version, uint8_t r, uint8_t g, uint8_t b,
                              uint8_t restrict_group = 0) {
  Command c = action(12, restrict_group);
  pack_rgb12(c, r, g, b);
  c[5] = 0x01;
  c[6] = version & 0x3F;
  return c;
}

// Action 15 — éteint, vide les configurations ; keep_globals = false efface aussi la couleur de fond
// et remet répétitions et GST par défaut.
inline Command do_reset(bool keep_globals = false, uint8_t restrict_group = 0) {
  Command c = action(15, restrict_group);
  c[6] = keep_globals ? 0x20 : 0;
  return c;
}

// ---- Encodage ---------------------------------------------------------------------------

inline std::vector<uint8_t> encode_bits(const Command &cmd) {
  Command enc(cmd);
  uint32_t sum = 0;
  for (size_t i = 2; i < enc.size(); i++) {
    enc[i] = ENC[cmd[i] & 0x3F];
    sum += enc[i];
  }
  enc[1] = ENC[(sum >> 2) & 0x3F];

  std::vector<uint8_t> bits;
  for (uint8_t byte : enc) {
    for (int i = 0; i < 8; i++) {
      uint8_t bit = (byte >> i) & 1;
      if (!bits.empty() || bit)
        bits.push_back(bit);
    }
  }
  while (!bits.empty() && bits.back() == 0)
    bits.pop_back();
  return bits;
}

// Durées brutes : > 0 = porteuse (mark), < 0 = silence (space), en µs.
inline std::vector<int32_t> to_timings(const std::vector<uint8_t> &bits, uint32_t bit_us = PIXMOB_BIT_US) {
  std::vector<int32_t> out;
  size_t i = 0;
  while (i < bits.size()) {
    size_t j = i;
    while (j < bits.size() && bits[j] == bits[i])
      j++;
    int32_t d = int32_t((j - i) * bit_us);
    out.push_back(bits[i] ? d : -d);
    i = j;
  }
  return out;
}

}  // namespace pixmob
