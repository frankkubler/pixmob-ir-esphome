// pixmob_ir.h — pilotage de bracelets PixMob IR depuis ESPHome
// File d'émission non bloquante, zones (une lumière HA par groupe), maintien allumé,
// programmation du groupe, scan et test firmware.
#pragma once

#include <cmath>
#include <deque>
#include <string>
#include <vector>

#include "esphome/core/application.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"
#include "esphome/components/light/light_state.h"
#include "esphome/components/remote_transmitter/remote_transmitter.h"

#include "pixmob_protocol.h"

#ifndef PIXMOB_CARRIER_HZ
#define PIXMOB_CARRIER_HZ 38000
#endif
#ifndef PIXMOB_GAP_MS
#define PIXMOB_GAP_MS 25  // silence entre deux trames
#endif

namespace pixmob {

static const char *const TAG = "pixmob";

// ---- File d'émission --------------------------------------------------------------------

class Sender {
 public:
  // Ajoute une commande, émise `times` fois (le bracelet peut rater la première trame s'il dort).
  // tag != 0 : retire d'abord une commande encore en attente avec le même tag, puis ajoute la
  // nouvelle en fin de file (pas d'embouteillage quand on fait glisser la roue des couleurs,
  // et l'ordre d'émission suit l'ordre des changements).
  void push(const Command &cmd, uint8_t times = 2, uint16_t tag = 0) {
    if (tag != 0) {
      for (auto it = this->queue_.begin(); it != this->queue_.end();)
        it = (it->tag == tag) ? this->queue_.erase(it) : it + 1;
    }
    if (this->queue_.size() >= 64) {
      ESP_LOGW(TAG, "File pleine, commande ignorée");
      return;
    }
    this->queue_.push_back({to_timings(encode_bits(cmd)), times, tag});
  }

  // À appeler très souvent (interval 10 ms) : émet une trame dès que la précédente est finie.
  void loop(esphome::remote_transmitter::RemoteTransmitterComponent *tx) {
    if (tx == nullptr || this->queue_.empty())
      return;
    const uint32_t now = esphome::millis();
    if (int32_t(now - this->busy_until_) < 0)
      return;

    Pending &p = this->queue_.front();
    auto call = tx->transmit();
    auto *data = call.get_data();
    data->set_carrier_frequency(PIXMOB_CARRIER_HZ);
    uint32_t total_us = 0;
    for (int32_t t : p.timings) {
      if (t > 0) {
        data->mark(uint32_t(t));
      } else {
        data->space(uint32_t(-t));
      }
      total_us += uint32_t(std::abs(t));
    }
    call.perform();
    this->busy_until_ = now + total_us / 1000 + PIXMOB_GAP_MS;

    if (--p.times == 0)
      this->queue_.pop_front();
  }

  void clear() { this->queue_.clear(); }
  size_t pending() const { return this->queue_.size(); }

 protected:
  struct Pending {
    std::vector<int32_t> timings;
    uint8_t times;
    uint16_t tag;
  };
  std::deque<Pending> queue_;
  uint32_t busy_until_{0};
};

inline Sender &sender() {
  static Sender s;
  return s;
}

// ---- Zones : une lumière Home Assistant par ID de groupe ---------------------------------

class Zones {
 public:
  // Appelé par on_state de chaque lumière : mémorise l'état et l'envoie tout de suite.
  void update(uint8_t group, esphome::light::LightState *light) {
    const auto &v = light->remote_values;
    Zone z{group, v.is_on(), 0, 0, 0};
    if (z.on) {
      const float k = v.get_brightness() * v.get_state() * 255.0f;
      z.r = uint8_t(std::lround(v.get_red() * k));
      z.g = uint8_t(std::lround(v.get_green() * k));
      z.b = uint8_t(std::lround(v.get_blue() * k));
    }
    this->upsert_(z);
    ESP_LOGI(TAG, "Groupe %u -> %s rgb(%u,%u,%u)", group, z.on ? "ON" : "OFF", z.r, z.g, z.b);
    this->send_(z);
    // « Tous » (groupe 0) écrase les autres zones : on les renvoie par-dessus.
    if (group == 0)
      for (const auto &o : this->zones_)
        if (o.group != 0 && o.on)
          this->send_(o);
  }

  // Renvoi périodique (< 60 s) pour empêcher la mise en veille des bracelets allumés.
  void keepalive() {
    for (const auto &z : this->zones_)
      if (z.group == 0 && z.on)
        this->send_(z, 1);
    for (const auto &z : this->zones_)
      if (z.group != 0 && z.on)
        this->send_(z, 1);
  }

  void forget_all() {
    for (auto &z : this->zones_)
      z.on = false;
  }

 protected:
  struct Zone {
    uint8_t group;
    bool on;
    uint8_t r, g, b;
  };

  void upsert_(const Zone &z) {
    for (auto &o : this->zones_)
      if (o.group == z.group) {
        o = z;
        return;
      }
    this->zones_.push_back(z);
  }

  // release = 0 : la couleur reste affichée comme couleur de fond (noir = éteint).
  void send_(const Zone &z, uint8_t times = 2) {
    sender().push(single_color_ext(z.on ? z.r : 0, z.on ? z.g : 0, z.on ? z.b : 0, T96, T32, T0, 0, z.group),
                  times, uint16_t(0x100 + z.group));
  }

  std::vector<Zone> zones_;
};

inline Zones &zones() {
  static Zones z;
  return z;
}

// ---- Actions de haut niveau ---------------------------------------------------------------

// Éteint toutes les lumières PixMob de l'appareil, vide la file et réinitialise les bracelets.
inline void all_off() {
  sender().clear();
  zones().forget_all();
  for (auto *light : esphome::App.get_lights())
    light->turn_off().set_transition_length(0).perform();
  sender().push(do_reset(false, 0), 3);
}

// Donne l'ID `new_id` (1..31) à tous les bracelets à portée, comme en salle :
// écrit l'emplacement 0 de l'EEPROM, sélectionne cet emplacement, puis vérifie.
inline bool program_group(int new_id) {
  if (new_id < 1 || new_id > 31) {
    ESP_LOGW(TAG, "ID de groupe %d invalide (1 à 31)", new_id);
    return false;
  }
  ESP_LOGI(TAG, "Programmation du groupe %d (emplacement 0)", new_id);
  sender().push(set_group_id(0, uint8_t(new_id), 0, 0, 0, true, 0), 3);
  sender().push(set_group_sel(0, 0, 255, 0, false, 0), 3);  // flash vert = accusé de réception
  // Vérification : bleu adressé au seul nouveau groupe.
  sender().push(single_color_ext(0, 0, 255, T0, T960, T192, 0, uint8_t(new_id)), 2);
  return true;
}

// Remet les 8 emplacements à 1 et sélectionne l'emplacement 0 (valeurs d'usine).
inline void factory_groups() {
  for (uint8_t sel = 0; sel < 8; sel++)
    sender().push(set_group_id(sel, 1, 0, 0, 0, true, 0), 2);
  sender().push(set_group_sel(0, 255, 255, 255, false, 0), 3);
}

// Une étape de scan : flash cyan adressé au seul groupe g.
inline void scan_step(int g) {
  sender().push(single_color_ext(0, 255, 255, T0, T480, T96, 0, uint8_t(g & 0x1F)), 2);
}

// Une étape de test firmware : flash magenta si le firmware vaut `version`.
inline void firmware_step(int version) { sender().push(ident_firmware(uint8_t(version), 255, 0, 255, 0), 2); }

// Flash libre (pour les automatisations Home Assistant : vagues, scintillement...).
inline void flash(int group, int r, int g, int b, int attack_ms, int sustain_ms, int release_ms, int chance_pct) {
  auto clamp8 = [](int v) { return uint8_t(v < 0 ? 0 : (v > 255 ? 255 : v)); };
  sender().push(single_color_ext(clamp8(r), clamp8(g), clamp8(b), time_key(attack_ms), time_key(sustain_ms),
                                 time_key(release_ms), chance_key(clamp8(chance_pct)), uint8_t(group & 0x1F)),
                2);
}

}  // namespace pixmob
