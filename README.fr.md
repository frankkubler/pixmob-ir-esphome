# PixMob IR → ESPHome / Home Assistant

[English](README.md) · **Français**

Pilote les bracelets PixMob infrarouges (X2 Gen 3 = carte PALM v2.6r1, firmware 0x08) depuis Home Assistant, et leur attribue un ID de groupe comme le fait PixMob avant un concert.

Protocole : [jamesw343/PixMob_IR](https://github.com/jamesw343/PixMob_IR), extrait du firmware. L'encodeur C++ a été vérifié bit à bit contre leur implémentation Python de référence.

## Contenu du dépôt

| Fichier | Rôle |
| --- | --- |
| `README.md`, `README.fr.md` | Documentation en anglais et en français |
| `components/pixmob_ir/` | Composant ESPHome externe : encodeur IR (`pixmob_protocol.h`) et file d'émission, zones, programmation (`pixmob_ir.h`) |
| `pixmob.yaml` | Paquet ESPHome : émetteur, lumières par zone, boutons, scripts, actions Home Assistant |
| `pixmob_zone.yaml` | Modèle d'une zone (une lumière RGB par groupe) |
| `example-device.yaml` | Configuration de l'appareil à coller dans ESPHome Builder |

ESPHome récupère le composant et le paquet directement depuis GitHub : rien à copier à la main dans `/config/esphome/`.

## Matériel

**Configuration par défaut — Seeed XIAO ESP32-S3 + émetteur Adafruit 5639 (sans soudure)**

- Seeed XIAO ESP32-S3, broches soudées
- Adafruit High Power Infrared LED Emitter (réf. 5639) : deux LED IR, MOSFET intégré
- un câble STEMMA JST PH 2 mm 3 broches vers prises femelles (réf. 3894)

| Fil du câble | Broche du XIAO |
| --- | --- |
| rouge (V+) | 5V |
| noir (GND) | GND |
| blanc (In) | D3 (GPIO4) |

Le fil In n'arrive que sur la grille du MOSFET (AO3406), sa résistance de rappel vers la masse et la LED témoin : alimenter V+ en 5 V double la puissance IR sans exposer la broche 3,3 V de l'ESP32-S3. Le XIAO doit être alimenté en USB-C. Évite D2 (GPIO3), une broche de démarrage de l'ESP32-S3.

Vise le plafond : il renvoie l'IR dans toute la pièce, comme les projecteurs PixMob qui arrosent la salle d'en haut.

**Variante à souder — 4 LED IR et un MOSFET**

```
5V du XIAO ─┬─[22Ω]─▶|─┐
            ├─[22Ω]─▶|─┤  4 × LED IR 940 nm (TSAL6400), anode côté résistance
            ├─[22Ω]─▶|─┤
            └─[22Ω]─▶|─┴── drain MOSFET (AO3400 ou IRLZ44N)
D3 (GPIO4) ──[100Ω]── grille ; 10 kΩ grille → GND ; source → GND
condensateur 470–1000 µF entre 5V et GND (près des LED)
```

**Autres cartes** (à régler dans `example-device.yaml`)

| Carte | `board` | `ir_pin` |
| --- | --- | --- |
| ESP32 générique | `esp32dev` | `GPIO4` |
| Seeed XIAO Smart IR Mate | `seeed_xiao_esp32c3` | `GPIO3` |
| Atom Lite, LED intégrée (courte portée) | `m5stack-atom` | `GPIO12` |

Pour vérifier que la LED émet, regarde-la avec la caméra frontale d'un téléphone : on voit en général un scintillement violet.

## Installation

1. Dans ESPHome Builder, crée un appareil et remplace son YAML par `example-device.yaml`, en mettant ton compte GitHub à la place de `TON_COMPTE` (deux endroits).
2. Ajoute dans `secrets.yaml` :
   - `pixmob_api_key` : générée avec `openssl rand -base64 32`
   - `wifi_ssid`
   - `wifi_password`
3. Choisis Install. Le premier flash se fait en USB, les suivants en OTA.
4. Home Assistant détecte l'appareil « PixMob ».

Le dépôt doit être public pour qu'ESPHome le récupère sans identifiants. ESPHome revérifie le composant une fois par jour (`refresh: 1d`) ; pour forcer une mise à jour après un `git push`, utilise *Clean Build Files* avant Install.

## Utilisation

**1. Trouver le groupe actuel (celui attribué pendant le concert)**

Appuie sur *Trouver le groupe actuel* et regarde le bracelet. L'appareil envoie un flash cyan à chaque groupe de 1 à 31, toutes les 1,5 s, et le capteur *Statut* affiche le numéro en cours. Le groupe du bracelet est celui pendant lequel il flashe.

**2. Programmer un groupe**

Règle *Groupe à programmer* (1 à 31), puis appuie sur *Programmer le groupe*. Le bracelet doit flasher vert (accusé de réception), puis bleu (test adressé au nouveau groupe).

⚠️ L'IR touche **tous les bracelets à portée**. Pour donner des groupes différents, programme-les un par un. Garde les autres hors du faisceau, par exemple dans une boîte fermée.

Côté technique : l'ID est écrit dans l'emplacement 0 de l'EEPROM, puis cet emplacement est sélectionné. Le bracelet possède 8 emplacements d'ID. Le groupe 0 est universel : chaque bracelet y appartient toujours. *Groupes d'usine* remet les 8 emplacements à 1.

**3. Zones**

Chaque zone apparaît comme une lumière RGB dans Home Assistant :

| Lumière | Groupe visé |
| --- | --- |
| *Tous les bracelets* | 0 (tous) |
| *Groupe 1* | 1 |
| *Groupe 2* | 2 |
| *Groupe 3* | 3 |

La couleur reste allumée : l'appareil la renvoie toutes les 20 s, car un bracelet s'endort après environ 60 s sans commande. Pour ajouter une zone, copie un bloc de `packages:` dans `pixmob.yaml`.

**4. Effets depuis Home Assistant**

L'action `esphome.pixmob_ir_flash` accepte :

| Paramètre | Valeur |
| --- | --- |
| `groupe` | 0 à 31 (0 = tous) |
| `rouge`, `vert`, `bleu` | 0 à 255 |
| `attaque_ms`, `maintien_ms`, `relache_ms` | en ms ; `relache_ms: 0` laisse la couleur allumée |
| `chance_pct` | 10 = seulement ~10 % des bracelets réagissent (scintillement) |

Exemple de vague qui parcourt les groupes 1, 2 et 3 :

```yaml
script:
  pixmob_vague:
    sequence:
      - repeat:
          for_each: [1, 2, 3]
          sequence:
            - action: esphome.pixmob_ir_flash
              data:
                groupe: "{{ repeat.item }}"
                rouge: 255
                vert: 0
                bleu: 80
                attaque_ms: 96
                maintien_ms: 192
                relache_ms: 480
                chance_pct: 100
            - delay: { milliseconds: 250 }
```

## Dépannage

**Le bracelet ne réagit à rien.**

- Vérifie les piles (2 × CR2032).
- Vérifie que la LED IR émet (caméra du téléphone ; la LED témoin rouge de la carte Adafruit clignote aussi) et qu'elle vise bien le bracelet.

**Je veux connaître la version du firmware.**

Utilise *Tester le firmware* : le bracelet flashe magenta quand *Statut* affiche sa version. On attend 0x08 sur un X2 Gen 3.

**Le bracelet réagit mal en général.**

Passe la durée d'un créneau de 694 à 700 µs : ligne `#define PIXMOB_BIT_US` dans `components/pixmob_ir/pixmob_protocol.h`.

**Le bracelet a pris un mauvais groupe.**

Utilise *Groupes d'usine*. Si cela ne suffit pas, appuie sur *Tout éteindre*.

## Crédits

- Protocole, table d'encodage et commandes de groupe : [jamesw343/PixMob_IR](https://github.com/jamesw343/PixMob_IR) (MIT, voir `THIRD_PARTY_NOTICES.md`).
- Premières captures et durées des créneaux : [danielweidman/pixmob-ir-reverse-engineering](https://github.com/danielweidman/pixmob-ir-reverse-engineering) (MIT).
