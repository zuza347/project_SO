#pragma once

#include <stdio.h>
#include <stdbool.h>
#include <stdlib.h>
#include <errno.h>
#include <signal.h>
#include <sys/msg.h>
#include <sys/ipc.h>
#include <sys/sem.h>
#include "low.h"
#include "global.h"
#include "colors.h"
#include "loggin.h"
#include "config.h"


//zmienne globalne
#ifndef FAILURE
#define FAILURE -1
#endif

bool SECURITY_OPEN= true;
int SECURITY_MSQID;
int MUSEUM_SEMID;
SecurityMsq MSQ_SECURITY;

static inline void __close_security_handler(int sig){
    (void)sig;
    SECURITY_OPEN=false;
}

static inline void __set_close_complex_handler(){
    struct sigaction handler;
    handler.sa_handler=__close_security_handler;
    sigemptyset(&handler.sa_mask);
    handler.sa_flags=0;
    sigaction(SIG_EVACUATE,&handler,0);
}
static inline void __access_security_msq(){
    key_t key=get_ipc_key(KEY_SECURITY_MSQ);
    if((SECURITY_MSQID=msgget(key,0600))==FAILURE){
        perror("ochrona-msgget");
        exit(EXIT_FAILURE);
    }
}
static inline void setup(void){
    __set_close_complex_handler();
    set_config_vars();
    __access_security_msq();
}
static inline bool verify_baggage(int x,int y,int z){
    return (x<=BAG_MAX_X && y<=BAG_MAX_Y && z<=BAG_MAX_Z);
}

static inline void security_open(void){
    key_t key=get_ipc_key(KEY_MUSEUM_SEM);
    if((MUSEUM_SEMID=semget(key,SEM_MUSEUM_NUM,0600))==FAILURE){
        perror("security-semget");
        exit(EXIT_FAILURE);
    }
    log_console(WHO__SECURITY, ACTION__OPENED, LOCATION__CASH_QUEUE, REASON__NONE);
}

static inline void security_handle_visitor(void){
    if(msgrcv(SECURITY_MSQID,&MSQ_SECURITY,sizeof(SecurityMsq)-sizeof(long),MSQ_SECURITY_CHECK,0)==FAILURE){
        if(errno==EINTR) return;
        perror("ochrona-msgrcv-check");
        exit(EXIT_FAILURE);
    }

    int target_pid=MSQ_SECURITY.visitor_pid;
    bool bag_ok=verify_baggage(MSQ_SECURITY.bag_x,MSQ_SECURITY.bag_y,MSQ_SECURITY.bag_z);
    
    MSQ_SECURITY.mtype=target_pid;

    if(MSQ_SECURITY.is_vip || bag_ok){
        MSQ_SECURITY.status=MSQ_SECURITY_PASS;
        log_console(WHO__SECURITY, ACTION__ENTERED, LOCATION__CASH_QUEUE, REASON__SPACE_AVAILABLE);
    }else{
        MSQ_SECURITY.status=MSQ_SECURITY_REJECT;
        log_console(WHO__SECURITY, ACTION__LEFT, LOCATION__CASH_QUEUE, REASON__NOT_ENOUGH_SPACE);
    }
    if(msgsnd(SECURITY_MSQID, &MSQ_SECURITY,sizeof(SecurityMsq)-sizeof(long),0)==FAILURE){
        perror("ochrona-msgsnd-pesponse");
        exit(EXIT_FAILURE);
    }
}
static inline void run_security_loop(void){
    while (SECURITY_OPEN){
        security_handle_visitor();
    }
}
static inline void security_close(void){
    log_console(WHO__SECURITY, ACTION__CLOSED, LOCATION__CASH_QUEUE, REASON__COMPLEX_CLOSED);
}