/*
 * esp_wem_my.h
 *
 *  Created on: 31. 7. 2025
 *      Author: marcel
 */

#pragma once


#include "esp_http_server.h"

#include "spiffs_browser.h"
#include "system_web.h"
#include "watch_setting.h"
#include "alarm_web.h"
#include "inverter_display_web.h"


// typ ukazatele na puvodni handler
typedef esp_err_t (*api_handler_t)(httpd_req_t *req);

// data, ktera si dame do user_ctx
typedef struct {
	api_handler_t fn; // skutecny handler
} route_ctx_t;


extern void web_server_start(void);
// registrace pres CORS wrapper
extern void register_api(httpd_handle_t server, const char *uri, httpd_method_t method, api_handler_t fn);

// jednou pro cely server zaregistruje univerzalni OPTIONS /*
extern void register_cors_options(httpd_handle_t server);


extern void register_system_web_handlers(httpd_handle_t server);

extern void register_spiffs_handlers(httpd_handle_t server);
