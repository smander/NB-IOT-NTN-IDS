#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "tq_ids/ids_classifier.h"
#include "traffic/flow_feeder.h"
#include "traffic/flow_normalizer.h"
#include "metrics/confusion_matrix.h"
#include "metrics/cri_tracker.h"
#include "satellite/coverage_model.h"
#include "resilience/resilience_agent.h"

#define DEFAULT_SIM_DURATION 86400
#define DEFAULT_BATTERY_MAH  2400.0f
#define DEFAULT_VOLTAGE      3.7f
#define DEFAULT_HARVEST_RATE 0.0f
#define DEFAULT_BASELINE_ACC 0.97f

typedef struct {
    uint32_t sim_duration;
    float battery_mah;
    float voltage;
    float harvest_rate;
    float baseline_accuracy;
    char pass_schedule_path[256];
    char test_data_path[256];
    char output_csv_path[256];
    int verbose;
} sim_config_t;

static void config_defaults(sim_config_t *cfg) {
    cfg->sim_duration = DEFAULT_SIM_DURATION;
    cfg->battery_mah = DEFAULT_BATTERY_MAH;
    cfg->voltage = DEFAULT_VOLTAGE;
    cfg->harvest_rate = DEFAULT_HARVEST_RATE;
    cfg->baseline_accuracy = DEFAULT_BASELINE_ACC;
    strcpy(cfg->pass_schedule_path, "src/satellite/pass_schedules/uniform_6pass.csv");
    strcpy(cfg->test_data_path, "data/ciciot2023/test_set.bin");
    strcpy(cfg->output_csv_path, "");
    cfg->verbose = 0;
}

static int parse_config_file(sim_config_t *cfg, const char *path) {
    FILE *f = fopen(path, "r");
    if (!f) return -1;

    char line[512];
    while (fgets(line, sizeof(line), f)) {
        char key[64], val[256];
        if (line[0] == '#' || line[0] == '\n') continue;
        if (sscanf(line, "%63[^=]=%255s", key, val) == 2) {
            if (strcmp(key, "sim_duration") == 0) cfg->sim_duration = (uint32_t)atoi(val);
            else if (strcmp(key, "battery_mah") == 0) cfg->battery_mah = (float)atof(val);
            else if (strcmp(key, "voltage") == 0) cfg->voltage = (float)atof(val);
            else if (strcmp(key, "harvest_rate") == 0) cfg->harvest_rate = (float)atof(val);
            else if (strcmp(key, "baseline_accuracy") == 0) cfg->baseline_accuracy = (float)atof(val);
            else if (strcmp(key, "pass_schedule") == 0) strncpy(cfg->pass_schedule_path, val, 255);
            else if (strcmp(key, "test_data") == 0) strncpy(cfg->test_data_path, val, 255);
            else if (strcmp(key, "output_csv") == 0) strncpy(cfg->output_csv_path, val, 255);
            else if (strcmp(key, "verbose") == 0) cfg->verbose = atoi(val);
        }
    }
    fclose(f);
    return 0;
}

int main(int argc, char **argv) {
    sim_config_t cfg;
    config_defaults(&cfg);

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--config") == 0 && i + 1 < argc) {
            if (parse_config_file(&cfg, argv[i + 1]) != 0) {
                fprintf(stderr, "Error: cannot open config file: %s\n", argv[i + 1]);
                return 1;
            }
            i++;
        }
    }

    coverage_model_t coverage;
    if (coverage_load(&coverage, cfg.pass_schedule_path) != 0) {
        fprintf(stderr, "Error: cannot load pass schedule: %s\n", cfg.pass_schedule_path);
        return 1;
    }
    printf("Loaded %d satellite passes\n", coverage.num_passes);

    flow_feeder_t feeder;
    if (flow_feeder_open(&feeder, cfg.test_data_path) != 0) {
        fprintf(stderr, "Error: cannot open test data: %s\n", cfg.test_data_path);
        return 1;
    }
    printf("Loaded test data: %u samples, %u features\n", feeder.num_samples, feeder.num_features);

    resilience_agent_t agent;
    resilience_agent_init(&agent, &coverage, cfg.battery_mah, cfg.voltage, cfg.harvest_rate);

    confusion_matrix_t cm;
    cm_init(&cm, NUM_CLASSES);

    cri_tracker_t cri;
    cri_init(&cri, cfg.baseline_accuracy);

    FILE *csv = NULL;
    if (cfg.output_csv_path[0] != '\0') {
        csv = fopen(cfg.output_csv_path, "w");
        if (csv) {
            fprintf(csv, "tick,connected,mode,predicted,true_label,correct,confidence,energy_ratio,cri,alerts_queued\n");
        }
    }

    printf("Running %u-second simulation...\n", cfg.sim_duration);
    for (uint32_t tick = 0; tick < cfg.sim_duration; tick++) {
        flow_sample_t sample;
        if (flow_feeder_next(&feeder, &sample) != 0) {
            flow_feeder_reset(&feeder);
            flow_feeder_next(&feeder, &sample);
        }

        ids_result_t result = resilience_agent_tick(&agent, sample.features, tick);

        int connected = coverage_is_connected(&coverage, tick);
        int correct = 0;

        if (result.predicted_class != 255) {
            correct = (result.predicted_class == sample.true_label) ? 1 : 0;
            cm_update(&cm, sample.true_label, result.predicted_class);
        }

        cri_update(&cri, correct, connected);

        if (csv) {
            fprintf(csv, "%u,%d,%d,%d,%d,%d,%.4f,%.6f,%.4f,%d\n",
                    tick, connected, (int)agent.mode,
                    result.predicted_class, sample.true_label, correct,
                    result.confidence, energy_ratio(&agent.energy),
                    cri_current(&cri), alert_buffer_count(&agent.alerts));
        }

        if (cfg.verbose && tick % 3600 == 0) {
            printf("  t=%5uh: mode=%d acc=%.3f cri=%.3f energy=%.1f%%\n",
                   tick / 3600, (int)agent.mode,
                   cm_accuracy(&cm), cri_average(&cri),
                   energy_ratio(&agent.energy) * 100.0f);
        }
    }

    if (csv) fclose(csv);
    flow_feeder_close(&feeder);

    printf("\n=== Simulation Results ===\n");
    printf("Duration: %u seconds\n", cfg.sim_duration);
    printf("Classified: %u, Skipped: %u, Alerts: %u, Transmitted: %u\n",
           agent.total_classified, agent.total_skipped,
           agent.total_alerts, agent.total_transmitted);
    printf("Overall accuracy: %.4f\n", cm_accuracy(&cm));
    printf("Weighted F1: %.4f\n", cm_weighted_f1(&cm));
    printf("CRI_avg: %.4f\n", cri_average(&cri));
    printf("CRI_connected: %.4f\n", cri_connected_avg(&cri));
    printf("CRI_disconnected: %.4f\n", cri_disconnected_avg(&cri));
    printf("Final energy: %.1f%%\n", energy_ratio(&agent.energy) * 100.0f);
    printf("Alerts remaining in buffer: %d\n", alert_buffer_count(&agent.alerts));

    printf("\n{\"accuracy\": %.6f, \"weighted_f1\": %.6f, "
           "\"cri_avg\": %.6f, \"cri_connected\": %.6f, \"cri_disconnected\": %.6f, "
           "\"classified\": %u, \"skipped\": %u, \"alerts\": %u, \"transmitted\": %u, "
           "\"energy_remaining\": %.6f}\n",
           cm_accuracy(&cm), cm_weighted_f1(&cm),
           cri_average(&cri), cri_connected_avg(&cri), cri_disconnected_avg(&cri),
           agent.total_classified, agent.total_skipped,
           agent.total_alerts, agent.total_transmitted,
           energy_ratio(&agent.energy));

    return 0;
}
