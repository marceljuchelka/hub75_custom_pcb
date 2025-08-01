/*
 * esp_wem_my.h
 *
 *  Created on: 31. 7. 2025
 *      Author: marcel
 */

#ifndef COMPONENTS_ESP_WEB_MY_INCLUDE_ESP_WEB_MY_H_
#define COMPONENTS_ESP_WEB_MY_INCLUDE_ESP_WEB_MY_H_
#include "esp_http_server.h"

extern void web_server_start(void);
extern void register_spiffs_handlers(httpd_handle_t server);

#endif /* COMPONENTS_ESP_WEB_MY_INCLUDE_ESP_WEB_MY_H_ */
