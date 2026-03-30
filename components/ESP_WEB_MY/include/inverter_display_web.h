#pragma once

#include "esp_http_server.h"

// Registrace API pro nastaveni zobrazeni menice.
void register_inverter_display_handlers(httpd_handle_t server);
