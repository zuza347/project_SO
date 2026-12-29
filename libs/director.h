#pragma once

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <unistd.h>
#include <errno.h>
#include <signal.h>
#include <string.h>
#include <sys/msg.h>
#include <sys/ipc.h>
#include <sys/sem.h>
#include <sys/shm.h>
#include <sys/wait.h>

#include "low.h"
#include "global.h"
#include "colors.h"
#include "loggin.h"
#include "config.h"
#include "random.h"

#if defined(__linux__)
union museum_semun {
    int val;
    struct semid_ds* buf;
    unsigned short* array;
    struct seminfo* __buf;
};
#endif

// -------------------- Zmienne lokalne procesu Dyrektora --------------------

static volatile sig_atomic_t DIRECTOR_RUNNING = 1;
static volatile sig_atomic_t GOT_EVAC_ACK = 0;
static volatile sig_atomic_t GOT_WAIT_ALARM = 0;

static int CASH_MSQID = -1;
static int SECURITY_MSQID = -1;
static int MUSEUM_SEMID = -1;
static int MUSEUM_SHMID = -1;

static pid_t CASHIER_PID = -1;
static pid_t SECURITY_PID = -1;

static pid_t ACTIVE_VISITORS[MAX_VISITORS_PER_DAY];
static int ACTIVE_VISITORS_COUNT = 0;

static bool DIRECTOR_ENTRY_PAUSED = false;

// -------------------- Obsluga sygnalow (async-signal-safe) --------------------

static inline void __director_stop_handler(int sig) {
    (void)sig;
    DIRECTOR_RUNNING = 0;
}

static inline void __director_evac_ack_handler(int sig) {
    (void)sig;
    GOT_EVAC_ACK = 1;
}

static inline void __director_alarm_handler(int sig) {
    (void)sig;
    GOT_WAIT_ALARM = 1;
}

static inline void __set_director_signal_handlers(void) {
    struct sigaction sa_stop;
    memset(&sa_stop, 0, sizeof(sa_stop));
    sa_stop.sa_handler = __director_stop_handler;
    sigemptyset(&sa_stop.sa_mask);
    if (sigaction(SIGINT, &sa_stop, NULL) == FAILURE ||
        sigaction(SIGTERM, &sa_stop, NULL) == FAILURE) {
        perror("director-sigaction-stop");
        exit(EXIT_FAILURE);
    }

    struct sigaction sa_ack;
    memset(&sa_ack, 0, sizeof(sa_ack));
    sa_ack.sa_handler = __director_evac_ack_handler;
    sigemptyset(&sa_ack.sa_mask);
    if (sigaction(SIG_RESUME_ENTRY, &sa_ack, NULL) == FAILURE) {
        perror("director-sigaction-ack");
        exit(EXIT_FAILURE);
    }

    struct sigaction sa_alarm;
    memset(&sa_alarm, 0, sizeof(sa_alarm));
    sa_alarm.sa_handler = __director_alarm_handler;
    sigemptyset(&sa_alarm.sa_mask);
    if (sigaction(SIGALRM, &sa_alarm, NULL) == FAILURE) {
        perror("director-sigaction-alarm");
        exit(EXIT_FAILURE);
    }
}

// -------------------- Tworzenie i usuwanie struktur IPC --------------------

static inline void __cleanup_director_ipcs(void) {
    if (CASH_MSQID != -1) {
        if (msgctl(CASH_MSQID, IPC_RMID, NULL) == FAILURE && errno != EINVAL && errno != EIDRM) {
            perror("director-msgctl-cash-rmid");
        }
        CASH_MSQID = -1;
    }
    if (SECURITY_MSQID != -1) {
        if (msgctl(SECURITY_MSQID, IPC_RMID, NULL) == FAILURE && errno != EINVAL && errno != EIDRM) {
            perror("director-msgctl-security-rmid");
        }
        SECURITY_MSQID = -1;
    }
    if (MUSEUM_SEMID != -1) {
        if (semctl(MUSEUM_SEMID, 0, IPC_RMID) == FAILURE && errno != EINVAL && errno != EIDRM) {
            perror("director-semctl-rmid");
        }
        MUSEUM_SEMID = -1;
    }
    if (MUSEUM_SHMID != -1) {
        if (shmctl(MUSEUM_SHMID, IPC_RMID, NULL) == FAILURE && errno != EINVAL && errno != EIDRM) {
            perror("director-shmctl-rmid");
        }
        MUSEUM_SHMID = -1;
    }
}

static inline void __remove_stale_ipcs_by_keys(void) {
    int id;
    if ((id = msgget(get_ipc_key(KEY_CASH_MSQ), 0600)) != -1) msgctl(id, IPC_RMID, NULL);
    if ((id = msgget(get_ipc_key(KEY_SECURITY_MSQ), 0600)) != -1) msgctl(id, IPC_RMID, NULL);
    if ((id = semget(get_ipc_key(KEY_MUSEUM_SEM), 0, 0600)) != -1) semctl(id, 0, IPC_RMID);
    if ((id = shmget(get_ipc_key(KEY_MUSEUM_SHM), 0, 0600)) != -1) shmctl(id, IPC_RMID, NULL);
}

static inline void __create_director_ipcs(void) {
    __remove_stale_ipcs_by_keys();

    key_t k_cash = get_ipc_key(KEY_CASH_MSQ);
    key_t k_sec  = get_ipc_key(KEY_SECURITY_MSQ);
    key_t k_sem  = get_ipc_key(KEY_MUSEUM_SEM);
    key_t k_shm  = get_ipc_key(KEY_MUSEUM_SHM);

    CASH_MSQID = msgget(k_cash, IPC_CREAT | IPC_EXCL | 0600);
    if (CASH_MSQID == FAILURE) {
        perror("director-msgget-cash");
        exit(EXIT_FAILURE);
    }

    SECURITY_MSQID = msgget(k_sec, IPC_CREAT | IPC_EXCL | 0600);
    if (SECURITY_MSQID == FAILURE) {
        perror("director-msgget-security");
        __cleanup_director_ipcs();
        exit(EXIT_FAILURE);
    }

    MUSEUM_SEMID = semget(k_sem, SEM_MUSEUM_NUM, IPC_CREAT | IPC_EXCL | 0600);
    if (MUSEUM_SEMID == FAILURE) {
        perror("director-semget");
        __cleanup_director_ipcs();
        exit(EXIT_FAILURE);
    }

    union museum_semun arg;
    unsigned short init_vals[SEM_MUSEUM_NUM] = {
        1,
        (unsigned short)SECURITY_MAX_PER_STATION_CFG,
        (unsigned short)SECURITY_MAX_PER_STATION_CFG
    };
    arg.array = init_vals;
    if (semctl(MUSEUM_SEMID, 0, SETALL, arg) == FAILURE) {
        perror("director-semctl-setall");
        __cleanup_director_ipcs();
        exit(EXIT_FAILURE);
    }

    MUSEUM_SHMID = shmget(k_shm, sizeof(MuseumData), IPC_CREAT | IPC_EXCL | 0600);
    if (MUSEUM_SHMID == FAILURE) {
        perror("director-shmget");
        __cleanup_director_ipcs();
        exit(EXIT_FAILURE);
    }

    MuseumData* museum = (MuseumData*)shmat(MUSEUM_SHMID, NULL, 0);
    if (museum == (void*)-1) {
        perror("director-shmat-init");
        __cleanup_director_ipcs();
        exit(EXIT_FAILURE);
    }
    memset(museum, 0, sizeof(MuseumData));
    for (int i = 0; i < SECURITY_STATIONS_COUNT; i++) {
        museum->station_gender[i] = -1;
    }
    museum->director_pid = getpid();

    if (shmdt(museum) == FAILURE) {
        perror("director-shmdt-init");
    }
}

// -------------------- Pomocnicze funkcje daty i uruchamiania procesow --------------------

static inline void __advance_date(int* month, int* day, int* weekday) {
    (*weekday)++;
    if (*weekday > 7) *weekday = 1;

    (*day)++;
    int dim = 31;
    if (*month == 2) dim = 28;
    else if (*month == 4 || *month == 6 || *month == 9 || *month == 11) dim = 30;

    if (*day > dim) {
        *day = 1;
        (*month)++;
        if (*month > 12) *month = 1;
    }
}

static inline const char* __resolve_exec_path(const char* primary, const char* fallback) {
    if (access(primary, X_OK) == 0) return primary;
    if (access(fallback, X_OK) == 0) return fallback;
    return primary;
}

static inline pid_t __spawn_role(const char* primary, const char* fallback, const char* arg_name,
                                 int sim_time, int month, int day, int weekday) {
    const char* path = __resolve_exec_path(primary, fallback);
    pid_t pid = fork();
    if (pid == FAILURE) {
        perror("director-fork");
        return FAILURE;
    }
    if (pid == 0) {
        if (sim_time >= 0) {
            char buf[16];
            snprintf(buf, sizeof(buf), "%d", sim_time);
            setenv("MUSEUM_SIM_TIME", buf, 1);
            snprintf(buf, sizeof(buf), "%d", month);
            setenv("MUSEUM_SIM_MONTH", buf, 1);
            snprintf(buf, sizeof(buf), "%d", day);
            setenv("MUSEUM_SIM_DAY", buf, 1);
            snprintf(buf, sizeof(buf), "%d", weekday);
            setenv("MUSEUM_SIM_WEEKDAY", buf, 1);
        }
        execl(path, arg_name, (char*)NULL);
        perror("director-execl");
        _exit(EXIT_FAILURE);
    }
    return pid;
}

static inline void __track_visitor_pid(pid_t pid) {
    if (ACTIVE_VISITORS_COUNT < MAX_VISITORS_PER_DAY) {
        ACTIVE_VISITORS[ACTIVE_VISITORS_COUNT++] = pid;
    }
}

static inline void __remove_visitor_pid(pid_t pid) {
    for (int i = 0; i < ACTIVE_VISITORS_COUNT; i++) {
        if (ACTIVE_VISITORS[i] == pid) {
            ACTIVE_VISITORS[i] = ACTIVE_VISITORS[ACTIVE_VISITORS_COUNT - 1];
            ACTIVE_VISITORS_COUNT--;
            return;
        }
    }
}

static inline void __reap_finished_children(void) {
    int status = 0;
    pid_t pid;
    while ((pid = waitpid(-1, &status, WNOHANG)) > 0) {
        if (pid == CASHIER_PID) CASHIER_PID = -1;
        else if (pid == SECURITY_PID) SECURITY_PID = -1;
        else __remove_visitor_pid(pid);
    }
    if (pid == FAILURE && errno != ECHILD && errno != EINTR) {
        perror("director-waitpid-wnohang");
    }
}

static inline void __wait_for_pid(pid_t pid) {
    if (pid <= 0) return;
    int status = 0;
    while (waitpid(pid, &status, 0) == FAILURE) {
        if (errno == EINTR) continue;
        if (errno != ECHILD) perror("director-waitpid");
        break;
    }
}

// -------------------- Sterowanie sygnalami i raport dnia --------------------

static inline void __manage_capacity_signals(void) {
    if (SECURITY_PID <= 0) return;

    int visitors_count = 0;
    if (sem_operation(MUSEUM_SEMID, SEM_MUSEUM_SHM, SEM_WAIT) == SUCCESS) {
        MuseumData* museum = (MuseumData*)shmat(MUSEUM_SHMID, NULL, 0);
        if (museum != (void*)-1) {
            visitors_count = museum->visitors_count;
            if (shmdt(museum) == FAILURE) perror("director-shmdt-cap");
        }
        sem_operation(MUSEUM_SEMID, SEM_MUSEUM_SHM, SEM_SIGNAL);
    }

    if (visitors_count >= MUSEUM_MAX_CAPACITY && !DIRECTOR_ENTRY_PAUSED) {
        if (kill(SECURITY_PID, SIG_PAUSE_ENTRY) == FAILURE) {
            perror("director-kill-pause");
        } else {
            DIRECTOR_ENTRY_PAUSED = true;
            log_console(WHO__DIRECTOR, ACTION__PAUSED, LOCATION__MUSEUM, REASON__NOT_ENOUGH_SPACE);
        }
    } else if (visitors_count < MUSEUM_MAX_CAPACITY && DIRECTOR_ENTRY_PAUSED) {
        if (kill(SECURITY_PID, SIG_RESUME_ENTRY) == FAILURE) {
            perror("director-kill-resume");
        } else {
            DIRECTOR_ENTRY_PAUSED = false;
            log_console(WHO__DIRECTOR, ACTION__RESUMED, LOCATION__MUSEUM, REASON__SPACE_AVAILABLE);
        }
    }
}

static inline void __evacuate_and_close_day(void) {
    log_console(WHO__DIRECTOR, ACTION__EVACUATING, LOCATION__MUSEUM, REASON__EVACUATION);

    // 1. Oznaczenie ewakuacji w SHM
    if (sem_operation(MUSEUM_SEMID, SEM_MUSEUM_SHM, SEM_WAIT) == SUCCESS) {
        MuseumData* museum = (MuseumData*)shmat(MUSEUM_SHMID, NULL, 0);
        if (museum != (void*)-1) {
            museum->is_evacuating = true;
            museum->is_entry_blocked = true;
            if (shmdt(museum) == FAILURE) perror("director-shmdt-evac");
        }
        sem_operation(MUSEUM_SEMID, SEM_MUSEUM_SHM, SEM_SIGNAL);
    }

    // 2. Sygnal ewakuacji do wszystkich aktywnych zwiedzajacych i oczekiwanie na ich wyjscie
    for (int i = 0; i < ACTIVE_VISITORS_COUNT; i++) {
        if (kill(ACTIVE_VISITORS[i], SIG_EVACUATE) == FAILURE && errno != ESRCH) {
            perror("director-kill-visitor-evac");
        }
    }
    while (ACTIVE_VISITORS_COUNT > 0) {
        pid_t vpid = ACTIVE_VISITORS[ACTIVE_VISITORS_COUNT - 1];
        __wait_for_pid(vpid);
        ACTIVE_VISITORS_COUNT--;
    }

    // 3. Sygnal ewakuacji do ochrony i oczekiwanie na potwierdzenie SIGUSR2 (bez busy waiting)
    if (SECURITY_PID > 0) {
        sigset_t wait_mask, old_mask, block_mask;
        sigemptyset(&block_mask);
        sigaddset(&block_mask, SIG_RESUME_ENTRY);
        sigaddset(&block_mask, SIGALRM);

        GOT_EVAC_ACK = 0;
        GOT_WAIT_ALARM = 0;
        sigprocmask(SIG_BLOCK, &block_mask, &old_mask);

        if (kill(SECURITY_PID, SIG_EVACUATE) == FAILURE && errno != ESRCH) {
            perror("director-kill-security-evac");
        } else {
            alarm(5); // zabezpieczenie przed zawieszeniem gdy proces ochrony zakonczyl sie wczesniej
            wait_mask = old_mask;
            while (!GOT_EVAC_ACK && !GOT_WAIT_ALARM) {
                sigsuspend(&wait_mask);
            }
            alarm(0);
        }
        sigprocmask(SIG_SETMASK, &old_mask, NULL);

        __wait_for_pid(SECURITY_PID);
        SECURITY_PID = -1;
    }

    // 4. Zamkniecie kasy
    if (CASHIER_PID > 0) {
        if (kill(CASHIER_PID, SIG_EVACUATE) == FAILURE && errno != ESRCH) {
            perror("director-kill-cashier-evac");
        }
        __wait_for_pid(CASHIER_PID);
        CASHIER_PID = -1;
    }

    log_console(WHO__DIRECTOR, ACTION__CLOSED, LOCATION__MUSEUM, REASON__MUSEUM_CLOSED);
}

static inline char* __day_summary_data(void) {
    char* data = (char*)malloc(FILE_SIZE);
    if (!data) return NULL;
    data[0] = '\0';

    MuseumData* museum = (MuseumData*)shmat(MUSEUM_SHMID, NULL, 0);
    if (museum == (void*)-1) {
        perror("director-shmat-summary");
        return data;
    }

    snprintf(data, FILE_SIZE,
             "| sold: %d | reserved: %d | returned: %d | revenue: %d PLN | entered: %d | rejected: %d | left: %d |",
             museum->tickets_sold_today,
             museum->tickets_reserved_today,
             museum->returned_tickets,
             museum->revenue_pln,
             museum->entered_count,
             museum->rejected_count,
             museum->left_count);

    if (shmdt(museum) == FAILURE) {
        perror("director-shmdt-summary");
    }
    return data;
}

static inline void __run_single_day(int month, int day, int weekday) {
    char header[128];
    snprintf(header, sizeof(header), "Dzien %02d.%02d (dzien tygodnia: %d)", day, month, weekday);
    printf_clr(bold_underline_cyan, "\n=== %s ===\n", header);

    int close_time = museum_close_time_for_day(
        month, day, weekday,
        MUSEUM_CLOSE_TIME, MUSEUM_NOCTURNE_CLOSE_TIME, MUSEUM_FREE_EVENING_CLOSE_TIME
    );
    if (close_time == 0) {
        log_console(WHO__DIRECTOR, ACTION__CLOSED, LOCATION__MUSEUM, REASON__MUSEUM_CLOSED);
        return;
    }

    int last_entry_time = close_time - MUSEUM_EXIT_BEFORE_CLOSE_MIN;
    ACTIVE_VISITORS_COUNT = 0;
    DIRECTOR_ENTRY_PAUSED = false;

    __create_director_ipcs();

    CASHIER_PID  = __spawn_role(PS_CASHIER_NAME,  "./cashier",  "cashier",  -1, month, day, weekday);
    SECURITY_PID = __spawn_role(PS_SECURITY_NAME, "./security", "security", -1, month, day, weekday);
    if (CASHIER_PID == FAILURE || SECURITY_PID == FAILURE) {
        __evacuate_and_close_day();
        __cleanup_director_ipcs();
        return;
    }
    usleep(30000); // krotki czas na instalacje handlerow sygnalow w kasie i ochronie

    log_console(WHO__DIRECTOR, ACTION__OPENED, LOCATION__MUSEUM, REASON__NONE);

    // Glowna petla dnia (minuta po minucie od otwarcia do zamkniecia)
    for (int current_time = MUSEUM_OPEN_TIME; DIRECTOR_RUNNING && current_time < close_time; current_time++) {
        __reap_finished_children();
        __manage_capacity_signals();

        // Nowi zwiedzajacy wchodza tylko przed godzina rozpoczecia wyjsc (30 min przed zamknieciem)
        if (current_time < last_entry_time && rand_int(1, 100) <= VISITOR_SPAWN_PERC) {
            pid_t vpid = __spawn_role(PS_VISITOR_NAME, "./visitor", "visitor", current_time, month, day, weekday);
            if (vpid > 0) {
                __track_visitor_pid(vpid);
            }
        }

        if (SLEEP_ACTIVE) {
            imitate_time(1);
        } else {
            usleep(5000); // 5 ms / minute symulacji - plynna petla bez 100% CPU
        }
    }

    __evacuate_and_close_day();
    log_console_with_data(WHO__DIRECTOR, ACTION__REPORTED, LOCATION__MUSEUM, REASON__NONE, __day_summary_data);
    __cleanup_director_ipcs();
}

// -------------------- Glowna funkcja Dyrektora --------------------

static inline void setup_director(void) {
    srand((unsigned int)(time(NULL) ^ getpid()));
    set_config_vars();
    check_config();
    __set_director_signal_handlers();
    DIRECTOR_RUNNING = 1;
}

// max_days == 0 -> petla nieskonczona kolejnych dni (do Ctrl+C / SIGINT / SIGTERM)
// max_days >  0 -> wykonuje dokladnie max_days dni symulacji w petli
static inline void run_director(int max_days) {
    setup_director();

    int month = MUSEUM_MONTH;
    int day = MUSEUM_DAY;
    int weekday = MUSEUM_DAY_OF_WEEK;
    int done_days = 0;

    while (DIRECTOR_RUNNING && (max_days == 0 || done_days < max_days)) {
        __run_single_day(month, day, weekday);
        done_days++;
        __advance_date(&month, &day, &weekday);

        if (DIRECTOR_RUNNING && (max_days == 0 || done_days < max_days)) {
            if (SLEEP_ACTIVE) sleep(1);
            else usleep(50000);
        }
    }

    __cleanup_director_ipcs();
    exit(EXIT_SUCCESS);
}

