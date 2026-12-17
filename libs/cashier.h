#pragma once

#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <signal.h>
#include <sys/ipc.h>
#include <sys/msg.h>
#include <sys/sem.h>

//#include "low.h"
#include "global.h"
//#include "colors.h"
#include "loggin.h"
#include "config.h"

bool CASH_OPEN=true;
int CASH_MSQID;
int MUSEUM_SEMID;


void __close_complex_handler(int sig){
    (void)sig;
    CASH_OPEN=false;
}

void __set_close_complex_handler(){
    struct sigaction handler;
    handler.sa_handler=__close_complex_handler;
    sigemptyset(&handler.sa_mask);
    handler.sa_flags=0;
    sigaction(SIG_EVACUATE, &handler,0);
}
void __access_cash_msq(){
    key_t key=get_ipc_key(KEY_CASH_MSQ);
    if((CASH_MSQID=msgget(key,0600))==FAILURE){
        perror("kasjer-msgget");
        exit(EXIT_FAILURE);
    }
}
void setup(){
    __set_close_complex_handler();
    set_config_vars();
    __access_cash_msq();
}

//praca kasy, moduly
static inline void cashier_open(void) {
    key_t key=get_ipc_key(KEY_MUSEUM_SEM);
    MUSEUM_SEMID=semget(key,SEM_MUSEUM_EUM,0600);
    if (MUSEUM_SEMID == FAILURE) {
         perror("cashier-semget"); exit(EXIT_FAILURE); 
        }
    sem_operation(MUSEUM_SEMID, SEM_MUSEUM_SHM, SEM_WAIT); log_console(WHO__CASHIER, ACTION__OPENED, LOCATION__CASH_QUEUE, REASON__NONE);
     sem_operation(MUSEUM_SEMID, SEM_MUSEUM_SHM, SEM_SIGNAL);
}
static inline void cashier_handle_client(void){
    if (msgrcv(CASH_MSQID, &MSQ_CASH, sizeof(MSQ_CASH.mvalue), MSQ_CASH_BUY, 0) == FAILURE) { 
        if (errno == EINTR) return; // Przerwanie sygnałem ewakuacji
         perror("kasjer-msgrcv-buy"); exit(EXIT_FAILURE);
    }
    log_console(WHO__CASHIER, ACTION__RECIVED_PAY, LOCATION__CASH_QUEUE, REASON__NONE);
    MSQ_CASH.mtype = MSQ_CASH_BILL;
     if (msgsnd(CASH_MSQID, &MSQ_CASH, sizeof(MSQ_CASH.mvalue), 0) == FAILURE) {
         perror("kasjer-msgsnd-bill"); exit(EXIT_FAILURE); }
}
static inline void run_cashier_loop(void) { 
    while (CASH_OPEN) {
         cashier_handle_client();
     } 
}

static inline void cashier_close(void) { 
    log_console(WHO__CASHIER, ACTION__CLOSED, LOCATION__CASH_QUEUE, REASON__COMPLEX_CLOSED);
 }