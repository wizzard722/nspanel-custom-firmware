"""Show in the ESPHome output which NSPanel firmware version is being built; adds nothing to the firmware."""

import logging

import esphome.config_validation as cv
import esphome.final_validate as fv

_LOGGER = logging.getLogger(__name__)

CONFIG_SCHEMA = cv.Schema({})


def _log_version(config):
    _LOGGER.info("NSPanel custom firmware %s", fv.full_config.get()["esphome"]["project"]["version"])
    return config


FINAL_VALIDATE_SCHEMA = _log_version


async def to_code(config):
    pass
