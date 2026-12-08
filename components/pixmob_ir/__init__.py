"""Composant ESPHome pixmob_ir : encodeur du protocole IR PixMob + file d'émission.

Le composant n'a pas d'options : il rend disponibles pixmob_protocol.h et pixmob_ir.h
aux lambdas de la configuration (namespace pixmob::).
"""
import esphome.config_validation as cv

CODEOWNERS = []
DEPENDENCIES = ["remote_transmitter", "light"]

CONFIG_SCHEMA = cv.Schema({})


async def to_code(config):
    pass
