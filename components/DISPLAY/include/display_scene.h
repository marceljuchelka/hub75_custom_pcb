#ifndef DISPLAY_SCENE_H_
#define DISPLAY_SCENE_H_

#include <stdint.h>

void display_scene_prepare_frame(void);
uint8_t display_scene_background(void);
uint8_t display_scene_clock_foreground(void);
uint8_t display_scene_clock_separator(void);

#endif
