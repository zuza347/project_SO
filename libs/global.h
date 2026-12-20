#pragma once

#include <stdio.h>
#include <sys/shm.h>
#include <sys/ipc.h>
#include <sys/msg.h>
#include <unistd.h>
#include <stdlib.h>
#include <time.h>
#include <sys/wait.h>
#include <sys/sem.h>
#include <signal.h>
#include <stdbool.h>
#include <errno.h>
#include <pthread.h>
#include <fcntl.h>
#include <string.h>
#include <stdarg.h>

#define MAX_VISITORS_PER_DAY 1440

extern int CASH_MSQID;
extern int SECURITY_MSQID;
extern int MUSEUM_SEMID;
extern int MUSEUM_SHMID;
extern bool CASH_OPEN;

enum GLOBAL_KEYS { 
    KEY_CASH_MSQ,
    KEY_SECURITY_MSQ,
    KEY_MUSEUM_SEM,
    KEY_MUSEUM_SHM 
};
//pamiec dzielona calego muzeum i kolejki IPC
struct MuseumData{
    int visitors_count;
    int pid_visitors[MAX_VISITORS_PER_DAY];
    bool is_entry_blocked;
}typedef MuseumData;

struct CashMsq{
    long mtype;
    int mvalue;
}typedef CashMsq;

extern CashMsq MSQ_CASH;

struct SecurityMsq{
    long mtype;
    int visitor_pid;
    int age;
    bool is_male;
    int bag_x,bag_y,bag_z;
    bool is_vip;
    int status;
}typedef SecurityMsq;

extern SecurityMsq MSQ_SECURITY;

//semafory sygnaly i stany

enum SEM_MUSEUM{
    SEM_MUSEUM_SHM,
    SEM_SECURITY_STATION_1,
    SEM_SECURITY_STATION_2,
    SEM_MUSEUM_NUM
};
enum SEM_OPERATIONS{
    SEM_WAIT=-1,
    SEM_SIGNAL=1
};
enum SIGNALS{
    SIG_PAUSE_ENTRY=SIGUSR1,
    SIG_RESUME_ENTRY=SIGUSR2,
    SIG_EVACUATE=SIGTERM
};
enum MSQ_CASH_STATE{
    MSQ_CASH_BUY=1,
    MSQ_CASH_BILL,
    MSQ_CASH_REFUND
};
enum MSQ_SECURITY_STATE{
    MSQ_SECURITY_CHECK=1,
    MSQ_SECURITY_PASS,
    MSQ_SECURITY_REJECT
};

static inline void sem_operation(int semid, int sem_num,int op){
    struct sembuf sb;
    sb.sem_num=sem_num;
    sb.sem_op=op;
    sb.sem_flg=0;
    if(semop(semid,&sb,1)==-1){
        perror("błąd operacji semop");
    }
}
static inline key_t get_ipc_key(int key_id){
    key_t key=ftok(".",key_id);
    if(key==-1){
        perror("błąd generowania klucza ftok");
        exit(EXIT_FAILURE);
    }
    return key;
}