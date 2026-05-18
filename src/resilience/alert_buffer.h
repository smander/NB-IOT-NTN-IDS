#ifndef ALERT_BUFFER_H
#define ALERT_BUFFER_H

#include <stdint.h>

#define ALERT_BUFFER_SIZE 256

typedef struct {
    uint32_t timestamp;
    uint8_t attack_class;
    float confidence;
    uint8_t priority;
} alert_entry_t;

typedef struct {
    alert_entry_t entries[ALERT_BUFFER_SIZE];
    int count;
} alert_buffer_t;

void alert_buffer_init(alert_buffer_t *buf);
void alert_buffer_push(alert_buffer_t *buf, const alert_entry_t *entry);
int alert_buffer_flush(alert_buffer_t *buf, alert_entry_t *out, int max_count);
int alert_buffer_count(const alert_buffer_t *buf);

#endif /* ALERT_BUFFER_H */
