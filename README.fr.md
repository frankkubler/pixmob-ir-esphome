# PixMob IR → ESPHome / Home Assistant

[English](README.md) · **Français**

Pilote les bracelets PixMob infrarouges (X2 Gen 3 = carte PALM v2.6r1, firmware 0x08) depuis Home Assistant, et leur attribue un ID de groupe comme le fait PixMob avant un concert.

Protocole : [jamesw343/PixMob_IR](https://github.com/jamesw343/PixMob_IR), extrait du firmware. L'encodeur C++ a été vérifié bit à bit contre leur implémentation Python de référence.

## Contenu du dépôt

| Fichier | Rôle |
| --- | --- |
| `README.md`, `README.fr.md` | Documentation en anglais et en français |
| `components/pixmob_ir/` | Composant ESPHome externe : encodeur IR (`pixmob_protocol.h`) et file d'émission, zones, programmation (`pixmob_ir.h`) |
| `pixmob.yaml` | Paquet ESPHome : émetteur, page web intégrée, lumières par zone, boutons, scripts, actions Home Assistant |
| `pixmob_zone.yaml` | Modèle d'une zone : une lumière RGB par groupe, ses effets et son réglage de vitesse |
| `example-device.yaml` | Configuration de l'appareil à coller dans ESPHome Builder |

ESPHome récupère le composant et le paquet directement depuis GitHub : rien à copier à la main dans `/config/esphome/`.

## Matériel

**Configuration par défaut — Seeed XIAO ESP32-S3 + émetteur IR haute puissance Adafruit (sans soudure)**

| Pièce | Référence | Où l'acheter (exemples) |
| --- | --- | --- |
| Adafruit High Power Infrared LED Emitter, STEMMA JST PH 2 mm | Adafruit 5639 | Gotronic (code 38067), Kiwi Electronics, Pimoroni, The Pi Hut |
| Câble STEMMA JST PH 2 mm 3 broches vers prises femelles, 200 mm | Adafruit 3894 | Kiwi Electronics, Opencircuit |
| Seeed XIAO ESP32-S3, broches soudées | — | Seeed Studio et ses revendeurs |
| Alimentation USB-C 5 V, 1 A ou plus | — | — |

N'importe quel câble JST PH **2,0 mm** à 3 broches convient aussi (pas XH 2,54 mm, pas SH 1,0 mm). Sur un câble générique, les couleurs ne veulent rien dire : sur le connecteur de la carte, **la broche du milieu est toujours V+** ; la sérigraphie indique laquelle des broches extérieures est GND et laquelle est In.

**Branchement**

```
 Adafruit 5639                  Seeed XIAO ESP32-S3
┌───────────────┐              ┌──────────────────┐
│ V+  ──────────┼──── rouge ───┤ 5V               │
│ GND ──────────┼──── noir ────┤ GND              │
│ In  ──────────┼──── blanc ───┤ D3 (GPIO4)       │
└───────────────┘              └──────────────────┘
```

**À propos de la carte** (d'après le schéma publié par Adafruit)

- Deux LED IR 940 nm, **l'une orientée vers le haut et l'autre vers l'avant**, chacune avec sa résistance de 22 Ω, commutées par un MOSFET canal N AO3406. Adafruit annonce plus de 10 m de portée.
- En 5 V, la carte consomme environ 200 mA par LED (400 mA au total) pendant les impulsions ; en 3,3 V, environ la moitié. Une alimentation USB de 1 A suffit, Wi-Fi du XIAO compris.
- La broche In n'arrive que sur la grille du MOSFET, une résistance de rappel de 10 kΩ vers la masse et la LED témoin rouge. Rien ne la relie à V+ : alimenter V+ en 5 V double la puissance IR sans exposer la broche 3,3 V de l'ESP32-S3. (Adafruit conseille en général d'alimenter V+ à la tension logique du microcontrôleur ; brancher V+ sur le 3V3 marche aussi, avec moins de portée.)
- La **LED verte** indique l'alimentation. La **LED rouge** s'allume dès que les LED IR émettent : pratique pour vérifier que l'ESP envoie bien, sans caméra.
- Un emplacement permet d'ajouter une LED IR 5 mm pour plus de couverture ; celle-là demande une soudure.

**Placement**

Pose la carte à plat, LED du dessus vers le plafond et LED de côté vers la pièce. Le plafond renvoie l'IR partout, comme les projecteurs PixMob qui arrosent la salle d'en haut : les bracelets réagissent quelle que soit leur orientation. Alimente le XIAO en USB-C. Évite D2 (GPIO3), une broche de démarrage de l'ESP32-S3.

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

## Installation

1. Dans ESPHome Builder, crée un appareil et remplace son YAML par `example-device.yaml`, en mettant ton compte GitHub à la place de `TON_COMPTE` (deux endroits).
2. Ajoute dans `secrets.yaml` :
   - `pixmob_api_key` : générée avec `openssl rand -base64 32`
   - `wifi_ssid`
   - `wifi_password`
   - `pixmob_ap_password` : mot de passe du point d'accès de l'appareil (8 caractères ou plus)
3. Choisis Install. Le premier flash se fait en USB, les suivants en OTA.
4. Home Assistant détecte l'appareil « PixMob ».

Le dépôt doit être public pour qu'ESPHome le récupère sans identifiants.

**Mises à jour.** `example-device.yaml` utilise `refresh: always` : à chaque validation ou installation, ESPHome récupère le dernier commit de `main`. Après un `git push`, il suffit d'appuyer sur Install. Deux choses à savoir :

- L'appareil ne se met jamais à jour tout seul : un nouveau commit n'arrive sur l'ESP que quand tu appuies sur Install (par le Wi-Fi une fois le premier flash fait).
- *Clean Build Files* ne rafraîchit pas la copie GitHub ; seul `refresh` le fait. Avec la valeur par défaut d'ESPHome (`refresh: 1d`), un push peut attendre jusqu'à 24 h.

Pour figer une version qui marche, pose un tag (`git tag v1.0.0 && git push --tags`) et remplace `main` par `v1.0.0` aux deux endroits de `example-device.yaml`.

## Page web

L'appareil sert sa propre page de pilotage, sans passer par Home Assistant : ouvre `http://pixmob-ir.local` (ou l'adresse IP de l'appareil) dans un navigateur sur le même réseau. Hors de chez toi, elle est accessible sur le point d'accès de l'appareil (voir plus bas). Elle a trois parties :

- **Zones** : chaque lumière de zone, avec marche/arrêt, luminosité, sélecteur de couleur et liste d'effets.
- **Vitesse des effets** : un curseur par zone.
- **Programmation des bracelets** : groupe à programmer, boutons de programmation, de scan, de test du firmware, des groupes d'usine et d'extinction, et la ligne de statut.

La page n'a pas de mot de passe par défaut. Pour en mettre un, décommente le bloc `web_server:` à la fin de `example-device.yaml` et ajoute `web_password` dans `secrets.yaml`.

## Hors de chez soi (mode autonome)

L'appareil fonctionne sans Home Assistant et sans le réseau de la maison :

1. Branche le XIAO sur n'importe quelle source USB (chargeur ou batterie externe).
2. Si le Wi-Fi de la maison est hors de portée, il ouvre son propre réseau Wi-Fi **PixMob** environ 15 s plus tard (mot de passe : `pixmob_ap_password`).
3. Rejoins-le depuis un téléphone ou un portable : la page de pilotage s'ouvre d'elle-même. Sinon, va sur `http://192.168.4.1`.

Ce qui rend cela possible :

- `web_server: local: true` embarque la page dans le firmware : elle s'affiche sans accès à Internet. Sans cette option, la page charge son script depuis Internet et reste blanche hors ligne.
- `api: reboot_timeout: 0s` et `wifi: reboot_timeout: 0s` : par défaut, ESPHome redémarre au bout de 15 min sans Home Assistant ou sans Wi-Fi de la maison, ce qui couperait les effets.
- Sur son point d'accès, l'appareil continue de chercher le réseau de la maison en arrière-plan, et s'y reconnecte tout seul au retour.

Conseils :

- Si le téléphone signale que le réseau n'a pas d'accès à Internet, choisis de rester connecté. Si la page ne se charge pas, coupe un instant les données mobiles.
- Préfère `http://192.168.4.1` : le nom `pixmob-ir.local` ne se résout pas toujours sur le point d'accès.
- Certaines batteries externes se coupent quand le courant consommé est faible ; si le XIAO s'éteint, prends-en une avec un mode « faible courant » ou « toujours allumé ».
- Les vitesses des effets et le groupe à programmer sont mémorisés ; les lumières démarrent éteintes à chaque mise sous tension.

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


**5. Clignotement et rotation de couleurs**

Chaque lumière de zone propose trois effets, depuis la page web ou Home Assistant :

| Effet | Ce que font les bracelets |
| --- | --- |
| *Clignotement* | Clignotent dans la couleur de la lumière |
| *Clignotement multicolore* | Clignotent en changeant de couleur à chaque fois : rouge, orange, jaune, vert, cyan, bleu, violet, magenta |
| *Arc-en-ciel* | Passent en fondu d'une teinte à la suivante, sans s'éteindre |

Le curseur *Vitesse …* de la zone règle la période, de 150 à 5000 ms (un clignotement ou un changement de couleur par période). La luminosité s'applique à tous les effets. Deux zones peuvent jouer des effets différents en même temps, par exemple le groupe 1 qui clignote vite en rouge et le groupe 2 en arc-en-ciel lent.

Depuis une automatisation Home Assistant :

```yaml
- action: number.set_value
  target: { entity_id: number.pixmob_vitesse_groupe_1 }
  data: { value: 300 }
- action: light.turn_on
  target: { entity_id: light.pixmob_groupe_1 }
  data: { effect: Clignotement multicolore, brightness_pct: 100 }
```

Chaque pas coûte une trame IR (environ 70 ms d'émission), et les zones animées se partagent l'émetteur. Garde une période d'au moins 150 ms environ par zone animée : avec 3 zones animées en même temps, vise 450 ms ou plus. Les bracelets clignotent d'eux-mêmes à partir des durées contenues dans la trame : une trame perdue saute un pas, sans laisser un bracelet allumé.

## Dépannage

**Le bracelet ne réagit à rien.**

- Vérifie les piles (2 × CR2032).
- LED verte éteinte sur la carte Adafruit : V+ n'est pas alimenté (vérifie le fil rouge et la broche 5V).
- LED rouge qui ne clignote jamais quand tu allumes une lumière : le signal n'arrive pas à la carte (fil blanc, D3, `ir_pin`).
- LED rouge qui clignote mais rien ne se passe : vise le plafond avec la LED du dessus, ou rapproche-toi pour tester.

**Je veux connaître la version du firmware.**

Utilise *Tester le firmware* : le bracelet flashe magenta quand *Statut* affiche sa version. On attend 0x08 sur un X2 Gen 3.

**Le bracelet réagit mal en général.**

Passe la durée d'un créneau de 694 à 700 µs : ligne `#define PIXMOB_BIT_US` dans `components/pixmob_ir/pixmob_protocol.h`.

**Le bracelet a pris un mauvais groupe.**

Utilise *Groupes d'usine*. Si cela ne suffit pas, appuie sur *Tout éteindre*.

## Crédits

- Protocole, table d'encodage et commandes de groupe : [jamesw343/PixMob_IR](https://github.com/jamesw343/PixMob_IR) (MIT, voir `THIRD_PARTY_NOTICES.md`).
- Premières captures et durées des créneaux : [danielweidman/pixmob-ir-reverse-engineering](https://github.com/danielweidman/pixmob-ir-reverse-engineering) (MIT).
