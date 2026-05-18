#include "resilience/alert_buffer.h"
#include <string.h>
#include <stdlib.h>

void alert_buffer_init(alert_buffer_t *buf) {
    memset(buf, 0, sizeof(*buf));
}

void alert_buffer_push(alert_buffer_t *buf, const alert_entry_t *entry) {
    if (buf->count < ALERT_BUFFER_SIZE) {
        buf->entries[buf->count++] = *entry;
    } else {
        int worst = 0;
        for (int i = 1; i < buf->count; i++) {
            if (buf->entries[i].priority < buf->entries[worst].priority ||
                (buf->entries[i].priority == buf->entries[worst].priority &&
                 buf->entries[i].timestamp < buf->entries[worst].timestamp)) {
                worst = i;
            }
        }
        if (entry->priority >= buf->entries[worst].priority) {
            buf->entries[worst] = *entry;
        }
    }
}

static int compare_alerts(const void *a, const void *b) {
    const alert_entry_t *ea = (const alert_entry_t *)a;
    const alert_entry_t *eb = (const alert_entry_t *)b;
    if (ea->priority != eb->priority) return (int)eb->priority - (int)ea->priority;
    if (ea->timestamp < eb->timestamp) return -1;
    if (ea->timestamp > eb->timestamp) return 1;
    return 0;
}

int alert_buffer_flush(alert_buffer_t *buf, alert_entry_t *out, int max_count) {
    if (buf->count == 0) return 0;

    qsort(buf->entries, buf->count, sizeof(alert_entry_t), compare_alerts);

    int to_flush = (buf->count < max_count) ? buf->count : max_count;
    memcpy(out, buf->entries, to_flush * sizeof(alert_entry_t));

    int remaining = buf->count - to_flush;
    if (remaining > 0) {
        memmove(buf->entries, buf->entries + to_flush, remaining * sizeof(alert_entry_t));
    }
    buf->count = remaining;

    return to_flush;
}

int alert_buffer_count(const alert_buffer_t *buf) {
    return buf->count;
}
