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

#include "low.h"

// -------------------- Stale zgodne z Tematem 3 (Muzeum) --------------------
#define MAX_VISITORS_PER_DAY     1440
#define SECURITY_STATIONS_COUNT  2
#define SECURITY_MAX_PER_STATION 3
#define SECURITY_MAX_QUEUE_SKIP  5

#define CHILD_ACCOMPANY_MAX_AGE  10   // Dzieci ponizej 10 r.z. pod opieka doroslego
#define FREE_YOUTH_MAX_AGE       18   // Darmowy wstep do 18 r.z. (z rezerwacja online)
#define FREE_EEA_YOUTH_MAX_AGE   26   // Darmowy wstep do 26 r.z. dla obywateli/rezydentow UE/EOG

#define TICKET_PRICE_EEA         22   // PLN
#define TICKET_PRICE_NON_EEA     32   // PLN

#define BAG_MAX_X_DEFAULT        55   // cm
#define BAG_MAX_Y_DEFAULT        35   // cm
#define BAG_MAX_Z_DEFAULT        20   // cm

#define EXIT_BEFORE_CLOSE_MIN    30   // Opuszczanie sal 30 min przed zamknieciem

// Przesuniecie mtype dla odpowiedzi kierowanych do konkretnego PID
#define MSQ_PID_TYPE_OFFSET      100L

static inline long pid_to_mtype(pid_t pid) {
    return (long)pid + MSQ_PID_TYPE_OFFSET;
}

// -------------------- Klucze IPC --------------------
enum GLOBAL_KEYS {
    KEY_CASH_MSQ = 1,
    KEY_SECURITY_MSQ,
    KEY_MUSEUM_SEM,
    KEY_MUSEUM_SHM
};

// -------------------- Pamiec dzielona Muzeum --------------------
typedef struct MuseumData {
    int visitors_count;                        // Aktualna liczba osob w muzeum (<= N)
    int pid_visitors[MAX_VISITORS_PER_DAY];    // PIDy zwiedzajacych przebywajacych w muzeum
    bool is_entry_blocked;                     // Wstrzymanie wpuszczania (sygnal1)
    bool is_evacuating;                        // Ewakuacja (sygnal3)
    int tickets_sold_today;                    // Sprzedane bilety platne
    int tickets_reserved_today;                // Zarezerwowane darmowe bilety online
    int returned_tickets;                      // Bilety zwrocone z powodu bagazu
    int revenue_pln;                           // Laczny przychod (22 / 32 PLN)
    int entered_count;                         // Liczba osob wpuszczonych przez ochrone
    int rejected_count;                        // Liczba osob niewpuszczonych przez ochrone
    int left_count;                            // Liczba osob, ktore opuscily muzeum
    int station_count[SECURITY_STATIONS_COUNT];   // Aktualna liczba osob na stanowisku 1 i 2 (<= 3)
    int station_gender[SECURITY_STATIONS_COUNT];  // Plec na stanowisku: -1 brak/same dzieci, 0 K, 1 M
    int director_pid;                          // PID dyrektora do powiadomienia po ewakuacji
} MuseumData;

// -------------------- Kolejka komunikatow Kasy --------------------
typedef struct CashMsq {
    long mtype;
    int visitor_pid;
    int age;
    bool is_eea;
    bool is_online_reservation;
    bool is_free_evening;
    int price;          // 0 (darmowy), 22 (EOG), 32 (spoza EOG)
    int status;         // np. MSQ_CASH_TICKET, MSQ_CASH_NO_RES, MSQ_CASH_REFUND_OK
    int report_entered; // Do raportu ochrona -> kasa
    int report_rejected;
    int report_left;
} CashMsq;

// -------------------- Kolejka komunikatow Kontroli Bezpieczenstwa --------------------
typedef struct SecurityMsq {
    long mtype;
    int visitor_pid;
    int age;
    bool is_male;
    bool is_vip;
    bool has_child;
    bool has_ticket;
    bool is_free_ticket;
    bool has_dangerous_item;
    int bag_x, bag_y, bag_z;
    int status;         // MSQ_SECURITY_PASS lub przyczyna odrzucenia
} SecurityMsq;

// -------------------- Semafory, sygnaly i stany --------------------
enum SEM_MUSEUM {
    SEM_MUSEUM_SHM = 0,
    SEM_SECURITY_STATION_1,
    SEM_SECURITY_STATION_2,
    SEM_MUSEUM_NUM
};

enum SEM_OPERATIONS {
    SEM_WAIT = -1,
    SEM_SIGNAL = 1
};

enum SIGNALS {
    SIG_PAUSE_ENTRY = SIGUSR1,   // sygnal1: wstrzymanie wpuszczania
    SIG_RESUME_ENTRY = SIGUSR2,  // sygnal2: wznowienie wpuszczania
    SIG_EVACUATE = SIGTERM       // sygnal3: wszyscy opuszczaja muzeum
};

enum MSQ_CASH_STATE {
    MSQ_CASH_BUY = 1,
    MSQ_CASH_RESERVE,
    MSQ_CASH_REFUND,
    MSQ_CASH_SECURITY_REPORT,
    MSQ_CASH_TICKET,
    MSQ_CASH_NO_RESERVATION,
    MSQ_CASH_REFUND_OK,
    MSQ_CASH_REFUND_DENIED
};

enum MSQ_SECURITY_STATE {
    MSQ_SECURITY_CHECK = 1,
    MSQ_SECURITY_LEAVE,
    MSQ_SECURITY_PASS,
    MSQ_SECURITY_REJECT_BAG,
    MSQ_SECURITY_REJECT_DANGER,
    MSQ_SECURITY_REJECT_NO_TICKET,
    MSQ_SECURITY_REJECT_BLOCKED,
    MSQ_SECURITY_REJECT_FULL
};

// -------------------- Pomocnicze funkcje IPC --------------------
static inline int sem_operation(int semid, int sem_num, int op) {
    struct sembuf sb;
    sb.sem_num = (unsigned short)sem_num;
    sb.sem_op = (short)op;
    sb.sem_flg = 0;

    while (semop(semid, &sb, 1) == -1) {
        if (errno == EINTR) {
            continue;
        }
        perror("semop");
        return FAILURE;
    }
    return SUCCESS;
}

static inline key_t get_ipc_key(int key_id) {
    return get_key(key_id);
}

// -------------------- Reguly harmonogramu i biletow Muzeum --------------------
// weekday: 1=pon, 2=wt, 3=sr, 4=czw, 5=pt, 6=sob, 7=nd
static inline bool is_museum_open_day(int month, int day, int weekday) {
    if (weekday == 2) return false;                    // Wtorek: zamkniete
    if (month == 1 && day == 1) return false;          // 1 stycznia
    if (month == 5 && day == 1) return false;          // 1 maja
    if (month == 12 && day == 25) return false;        // 25 grudnia
    return true;
}

// Zwraca godzine zamkniecia w minutach od polnocy (0 jesli dzien zamkniety)
static inline int museum_close_time_for_day(int month, int day, int weekday, int normal_close, int nocturne_close, int free_evening_close) {
    if (!is_museum_open_day(month, day, weekday)) {
        return 0;
    }
    // Pierwszy piatek miesiaca (z wyjatkiem lipca i sierpnia): darmowy wieczor do 21:45
    if (weekday == 5 && day <= 7 && month != 7 && month != 8) {
        return free_evening_close;
    }
    // Srody i piatki: nokturny do 21:00
    if (weekday == 3 || weekday == 5) {
        return nocturne_close;
    }
    // Pon, czw, sob, nd: do 18:00
    return normal_close;
}

static inline bool is_free_evening_slot(int month, int day, int weekday, int time_min) {
    if (month == 7 || month == 8) return false;        // Z wyjatkiem lipca i sierpnia
    if (weekday != 5 || day > 7) return false;         // Pierwszy piatek miesiaca
    return (time_min >= 18 * 60 && time_min <= 21 * 60 + 45);
}

static inline bool is_entry_allowed_at_time(
    int month, int day, int weekday, int time_min,
    int open_time, int normal_close, int nocturne_close,
    int free_evening_close, int exit_before_close_min
) {
    int close_time = museum_close_time_for_day(
        month, day, weekday, normal_close, nocturne_close, free_evening_close
    );
    if (close_time == 0) return false;
    int last_entry = close_time - exit_before_close_min;
    return (time_min >= open_time && time_min < last_entry);
}

static inline bool is_eligible_for_free_ticket(int age, bool is_eea, bool is_free_evening) {
    if (is_free_evening) return true;
    if (age < FREE_YOUTH_MAX_AGE) return true;
    if (age < FREE_EEA_YOUTH_MAX_AGE && is_eea) return true;
    return false;
}
