#pragma once

#include <stdbool.h>
#include <stdint.h>

#define ALARM_MAX_ITEMS 16
#define MELODY_MAX_ITEMS 50
// Delsi labely kvuli UTF-8 diakritice (1 znak = 2 bajty).
#define ALARM_LABEL_MAX 128
#define MELODY_NAME_MAX 24
#define MELODY_PATTERN_MAX 1024

typedef struct {
    int id;
    bool enabled;
    uint8_t hh;
    uint8_t mm;
    uint8_t repeat_mask; /* bit0=Sun ... bit6=Sat */
    int melody_id;
    bool ramp_enabled;
    char label[ALARM_LABEL_MAX];
} alarm_item_t;

typedef struct {
    int id;
    char name[MELODY_NAME_MAX];
    uint16_t bpm;
    char pattern[MELODY_PATTERN_MAX]; /* format: "freq:dur,freq:dur,0:dur" */
} melody_item_t;
