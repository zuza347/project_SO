#pragma once
#include <stdbool.h>
#include "low.h"
#include "colors.h"

char* CONFIG_FILEPATH="./config/config";
char* LOGGING_FILEPATH="./logs/app.log";

//time
int TIME_PER_SEC;
int TIME_START;
int TIME_END;
//museum
int COMPLEX_OPEN_TIME,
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
    TIME_PER_SEC,
    TIME_START,
    TIME_END,
    COMPLEX_OPEN_TIME,
    COMPLEX_CLOSE_TIME,
    COMPLEX_MAX_CAPACITY,
    VISITOR_SPAWN_PERC,
    VISITOR_VIP_PERC,
    BAG_MAX_X,
    BAG_MAX_Y,
    BAG_MAX_Z,
    CASHIER_MIN_PAYMENT_TIME,
    CASHIER_MAX_PAYMENT_TIME
    CONFIG_SIZE
};
int CONFIG[CONFIG_SIZE]


int time_HHM(int hour, int min){
    return hour*60+min;
}
void load_config(){
    size_t size;
    char* config=read_file(CONFIG_FILEPATH, &size);
    bool START READING=false;
    bool TIME_VAR=false;
    char* option=alloc();
    int option_i;
    int sim_i=0;
    for(int i=0;i<=size;i++){
        if(config[i]=="="){
            option_i=0;
            START_READING=true;
            TIME_VAR=false;
            continue;
        }
        if(config[i]==":"){
            TIME_VAR=true;
        }
        if(config[i]=='\n'|| i=size){
            option[option_i]='\0';
            if(TIME_VAR){
                bool HOUR_NOW=true;
                int hour=0,min=0,buf_i=0;
                char buffer[4];
                for(int j=0,j<=option_i;j++){
                    if(option[j]==':'||j==option_i){
                        buffer[buf_i]='\0';
                        if(HOUR_NOW)hour=atoi(buffer);
                        else min=atoi(buffer);
                        buf_i=0;
                        HOUR_NOW=false;
                        continue;
                    }
                    config[sim_i]=time_HHMM(hour,min);
                }else{
                    CONFIG[sim_i]=atoi(option);
                }
                sim_i++;
                START_READING=false;
            }
            if(START_READING && config[i]!='\n' &&config[i]!='\r'){
                option[option_i]=config[i];
                option_i++;
            }
        }
        free(config);
        config=NULL;
    }
}

void set_config_vars(){
    load_config();
    TIME_PER_SEC=CONFIG[TIME__PER_SEC];
    TIME_START=CONFIG[TIME__START];
    TIME_END=CONFIG[TIME__END];

    COMPLEX_OPEN_TIME=CONFIG[COMPLEX__OPEN_TIME];
    COMPLEX_CLOSE_TIME=CONFIG[COMPLEX__CLOSE_TIME];

    CASHIER_MIN_PAYMENT_TIME=CONFIG[CASHIER__MIN_PAYMENT_TIME];
    CASHIER_MAX_PAYMENT_TIME=CONFIG[CASHIER__MAX_PAYMENT_TIME];
}