# main.cpp z angielskim, kotłem i pilotem jest tak duży, że stałe leżą za daleko od kodu
# ("dangerous relocation: l32r: literal target out of range"). Flaga kładzie je tuż przy każdej funkcji.
# Tylko pliki C++: przez build_flags trafiłaby też do asemblera ESP-IDF (przerwania, FreeRTOS).
import esphome.codegen as cg
import esphome.config_validation as cv

CONFIG_SCHEMA = cv.Schema({})


async def to_code(config):
    cg.add_cxx_build_flag("-mtext-section-literals")
