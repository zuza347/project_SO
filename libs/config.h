#pragma once
#include <stdbool.h>
#include <stdlib.h>

char *read_file(const char *path, size_t *out_size);
char* CONFIG_FILEPATH="../config/config.txt";
char* LOGGING_FILEPATH="../logs/app.log";

//time
int TIME_PER_SEC;
int TIME_START;
int TIME_END;
//museum
int COMPLEX_OPEN_TIME;
int COMPLEX_CLOSE_TIME;
int COMPLEX_MAX_CAPACITY;

//visitors
int VISITOR_SPAWN_PERC;
int VISITOR_VIP_PERC;

//bags
int BAG_MAX_X;
int BAG_MAX_Y;
int BAG_MAX_Z;

//cash
int CASHIER_MIN_PAYMENT_TIME;
int CASHIER_MAX_PAYMENT_TIME;



enum CONFIG_VARS{
    TIME__PER_SEC,
    TIME__START,
    TIME__END,
    COMPLEX__OPEN_TIME,
    COMPLEX__CLOSE_TIME,
    COMPLEX__MAX_CAPACITY,
    VISITOR__SPAWN_PERC,
    VISITOR__VIP_PERC,
    BAG__MAX_X,
    BAG__MAX_Y,
    BAG__MAX_Z,
    CASHIER__MIN_PAYMENT_TIME,
    CASHIER__MAX_PAYMENT_TIME,
    CONFIG_SIZE
};
int CONFIG[CONFIG_SIZE];

char *read_file(const char *path, size_t *out_size) {
    if (out_size) {
        *out_size = 0;
    }

    FILE *fp = fopen(path, "rb");
    if (!fp) {
        perror("fopen");
        return NULL;
    }

    if (fseek(fp, 0, SEEK_END) != 0) {
        perror("fseek");
        fclose(fp);
        return NULL;
    }

    long len = ftell(fp);
    if (len < 0) {
        perror("ftell");
        fclose(fp);
        return NULL;
    }

    rewind(fp);

    size_t size = (size_t)len;
    char *buffer = malloc(size + 1);
    if (!buffer) {
        perror("malloc");
        fclose(fp);
        return NULL;
    }

    size_t read_bytes = fread(buffer, 1, size, fp);
    fclose(fp);

    if (read_bytes != size) {
        perror("fread");
        free(buffer);
        return NULL;
    }

    buffer[size] = '\0';
    if (out_size) {
        *out_size = size;
    }

    return buffer;
}
int time_HHM(int hour, int min){
    return hour*60+min;
}
void load_config(void) {
    char *read_file(const char *path, size_t *out_size);
    size_t size = 0;
    char *config = read_file(CONFIG_FILEPATH, &size);
    if (!config) {
        return;
    }

    bool start_reading = false;
    bool time_var = false;
    char *option = malloc(256);
    if (!option) {
        free(config);
        return;
    }

    int option_i = 0;
    int sim_i = 0;

    for (size_t i = 0; i <= size && sim_i < CONFIG_SIZE; i++) {
        char ch = (i < size) ? config[i] : '\n';

        if (ch == '=') {
            option_i = 0;
            start_reading = true;
            time_var = false;
            continue;
        }

        if (start_reading && ch == ':') {
            time_var = true;
        }

        if (ch == '\n' || i == size) {
            if (start_reading) {
                option[option_i] = '\0';

                if (time_var) {
                    bool hour_now = true;
                    int hour = 0, min = 0, buf_i = 0;
                    char buffer[8];

                    for (int j = 0; j <= option_i; j++) {
                        if (option[j] == ':' || j == option_i) {
                            buffer[buf_i] = '\0';
                            if (hour_now) {
                                hour = atoi(buffer);
                                hour_now = false;
                            } else {
                                min = atoi(buffer);
                            }
                            buf_i = 0;
                        } else if (buf_i < (int)sizeof(buffer) - 1) {
                            buffer[buf_i++] = option[j];
                        }
                    }
                    CONFIG[sim_i] = time_HHM(hour, min);
                } else {
                    CONFIG[sim_i] = atoi(option);
                }

                sim_i++;
                start_reading = false;
                option_i = 0;
            }
            continue;
        }

        if (start_reading && ch != '\r' && option_i < 255) {
            option[option_i++] = ch;
        }
    }

    free(option);
    free(config);
}

void set_config_vars(){
    load_config();
    TIME_PER_SEC=CONFIG[TIME__PER_SEC];
    TIME_START=CONFIG[TIME__START];
    TIME_END=CONFIG[TIME__END];

    COMPLEX_OPEN_TIME=CONFIG[COMPLEX__OPEN_TIME];
    COMPLEX_CLOSE_TIME=CONFIG[COMPLEX__CLOSE_TIME];
    COMPLEX_MAX_CAPACITY = CONFIG[COMPLEX__MAX_CAPACITY];

    VISITOR_SPAWN_PERC = CONFIG[VISITOR__SPAWN_PERC];
    VISITOR_VIP_PERC = CONFIG[VISITOR__VIP_PERC];
    BAG_MAX_X = CONFIG[BAG__MAX_X];
    BAG_MAX_Y = CONFIG[BAG__MAX_Y];
     BAG_MAX_Z = CONFIG[BAG__MAX_Z];
    CASHIER_MIN_PAYMENT_TIME=CONFIG[CASHIER__MIN_PAYMENT_TIME];
    CASHIER_MAX_PAYMENT_TIME=CONFIG[CASHIER__MAX_PAYMENT_TIME];
}