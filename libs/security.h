#pragma once

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <unistd.h>
#include <errno.h>
#include <signal.h>
#include <pthread.h>
#include <sys/msg.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/sem.h>

#include "low.h"
#include "global.h"
#include "colors.h"
#include "loggin.h"
#include "config.h"
#include "random.h"

// -------------------- Struktura kolejki do kontroli --------------------
#define SECURITY_QUEUE_CAPACITY 256

typedef struct {
    SecurityMsq req;
    int skipped_count;  // Liczba osob, ktore przepuscil (max 5)
} SecurityQueueItem;

typedef struct {
    int station_id;
} StationWorkerArg;

// -------------------- Zmienne lokalne procesu Ochrony --------------------

static volatile sig_atomic_t SECURITY_OPEN = 1;
static volatile sig_atomic_t GOT_PAUSE_SIG = 0;
static volatile sig_atomic_t GOT_RESUME_SIG = 0;
static volatile sig_atomic_t GOT_EVAC_SIG = 0;

static bool ENTRY_PAUSED = false;

static int SECURITY_MSQID = -1;
static int CASH_MSQID = -1;
static int MUSEUM_SEMID = -1;
static int MUSEUM_SHMID = -1;

static pthread_mutex_t SEC_MUTEX = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t  SEC_COND  = PTHREAD_COND_INITIALIZER;

static SecurityQueueItem SEC_QUEUE[SECURITY_QUEUE_CAPACITY];
static int SEC_QUEUE_LEN = 0;

// Stan stanowisk kontroli (2 stanowiska, max 3 osoby, ta sama plec dla doroslych)
static int STATION_COUNT[SECURITY_STATIONS_COUNT] = {0, 0};
static int STATION_ADULT_COUNT[SECURITY_STATIONS_COUNT] = {0, 0};
static int STATION_GENDER[SECURITY_STATIONS_COUNT] = {-1, -1}; // -1 brak/dzieci, 0 K, 1 M

// -------------------- Obsluga sygnalow (async-signal-safe) --------------------

static inline void __security_signal_handler(int sig) {
    if (sig == SIG_PAUSE_ENTRY) {
        GOT_PAUSE_SIG = 1;
    } else if (sig == SIG_RESUME_ENTRY) {
        GOT_RESUME_SIG = 1;
    } else if (sig == SIG_EVACUATE) {
        GOT_EVAC_SIG = 1;
        SECURITY_OPEN = 0;
    }
}

static inline void __set_security_signal_handlers(void) {
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = __security_signal_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;

    if (sigaction(SIG_PAUSE_ENTRY, &sa, NULL) == FAILURE ||
        sigaction(SIG_RESUME_ENTRY, &sa, NULL) == FAILURE ||
        sigaction(SIG_EVACUATE, &sa, NULL) == FAILURE) {
        perror("security-sigaction");
        exit(EXIT_FAILURE);
    }
}

// -------------------- Dostep do IPC i Setup --------------------

static inline void __access_security_ipcs(void) {
    key_t key_sec = get_ipc_key(KEY_SECURITY_MSQ);
    if ((SECURITY_MSQID = msgget(key_sec, 0600)) == FAILURE) {
        perror("security-msgget-security");
        exit(EXIT_FAILURE);
    }

    key_t key_sem = get_ipc_key(KEY_MUSEUM_SEM);
    if ((MUSEUM_SEMID = semget(key_sem, SEM_MUSEUM_NUM, 0600)) == FAILURE) {
        perror("security-semget-museum");
        exit(EXIT_FAILURE);
    }

    key_t key_shm = get_ipc_key(KEY_MUSEUM_SHM);
    if ((MUSEUM_SHMID = shmget(key_shm, sizeof(MuseumData), 0600)) == FAILURE) {
        perror("security-shmget-museum");
        exit(EXIT_FAILURE);
    }

    // Kolejka kasy do biezacej komunikacji (opcjonalna przy izolowanym tescie)
    key_t key_cash = get_ipc_key(KEY_CASH_MSQ);
    CASH_MSQID = msgget(key_cash, 0600);
    if (CASH_MSQID == FAILURE && errno != ENOENT) {
        perror("security-msgget-cash");
    }
}

static inline void setup_security(void) {
    srand((unsigned int)getpid());
    set_config_vars();
    __set_security_signal_handlers();
    __access_security_ipcs();

    SECURITY_OPEN = 1;
    GOT_PAUSE_SIG = 0;
    GOT_RESUME_SIG = 0;
    GOT_EVAC_SIG = 0;
    ENTRY_PAUSED = false;
    SEC_QUEUE_LEN = 0;
    for (int i = 0; i < SECURITY_STATIONS_COUNT; i++) {
        STATION_COUNT[i] = 0;
        STATION_ADULT_COUNT[i] = 0;
        STATION_GENDER[i] = -1;
    }
}

// -------------------- Pomocnicze funkcje SHM i komunikacji z kasa --------------------

static inline MuseumData* __sec_attach_shm(void) {
    MuseumData* museum = (MuseumData*)shmat(MUSEUM_SHMID, NULL, 0);
    if (museum == (void*)-1) {
        perror("security-shmat");
        return NULL;
    }
    return museum;
}

static inline void __sec_detach_shm(MuseumData* museum) {
    if (shmdt(museum) == FAILURE) {
        perror("security-shmdt");
    }
}

static inline void __report_to_cashier(int entered, int rejected, int left) {
    if (CASH_MSQID == FAILURE) return;

    CashMsq report;
    memset(&report, 0, sizeof(report));
    report.mtype = MSQ_CASH_SECURITY_REPORT;
    report.report_entered = entered;
    report.report_rejected = rejected;
    report.report_left = left;

    if (msgsnd(CASH_MSQID, &report, sizeof(CashMsq) - sizeof(long), IPC_NOWAIT) == FAILURE) {
        if (errno != EAGAIN && errno != EINVAL && errno != EIDRM) {
            perror("security-msgsnd-cash-report");
        }
    }
}

static inline void __sync_station_to_shm(int station_id) {
    if (sem_operation(MUSEUM_SEMID, SEM_MUSEUM_SHM, SEM_WAIT) == FAILURE) return;

    MuseumData* museum = __sec_attach_shm();
    if (museum != NULL) {
        museum->station_count[station_id] = STATION_COUNT[station_id];
        museum->station_gender[station_id] = STATION_GENDER[station_id];
        __sec_detach_shm(museum);
    }

    sem_operation(MUSEUM_SEMID, SEM_MUSEUM_SHM, SEM_SIGNAL);
}

static inline void __notify_director_if_evacuated(void) {
    int director_pid = 0;
    int visitors_count = 0;
    bool is_evac = false;

    if (sem_operation(MUSEUM_SEMID, SEM_MUSEUM_SHM, SEM_WAIT) == FAILURE) return;

    MuseumData* museum = __sec_attach_shm();
    if (museum != NULL) {
        director_pid = museum->director_pid;
        visitors_count = museum->visitors_count;
        is_evac = museum->is_evacuating;
        __sec_detach_shm(museum);
    }

    sem_operation(MUSEUM_SEMID, SEM_MUSEUM_SHM, SEM_SIGNAL);

    if (is_evac && visitors_count == 0 && director_pid > 0) {
        if (kill(director_pid, SIG_RESUME_ENTRY) == FAILURE) {
            perror("security-kill-director");
        }
        log_console(WHO__SECURITY, ACTION__REPORTED, LOCATION__SECURITY_STATION, REASON__EVACUATION);
    }
}

static inline void __process_pending_signals(void) {
    if (GOT_PAUSE_SIG) {
        GOT_PAUSE_SIG = 0;
        pthread_mutex_lock(&SEC_MUTEX);
        ENTRY_PAUSED = true;
        pthread_mutex_unlock(&SEC_MUTEX);

        if (sem_operation(MUSEUM_SEMID, SEM_MUSEUM_SHM, SEM_WAIT) == SUCCESS) {
            MuseumData* museum = __sec_attach_shm();
            if (museum != NULL) {
                museum->is_entry_blocked = true;
                __sec_detach_shm(museum);
            }
            sem_operation(MUSEUM_SEMID, SEM_MUSEUM_SHM, SEM_SIGNAL);
        }
        log_console(WHO__SECURITY, ACTION__PAUSED, LOCATION__SECURITY_STATION, REASON__PAUSED_BY_DIRECTOR);
    }

    if (GOT_RESUME_SIG) {
        GOT_RESUME_SIG = 0;
        pthread_mutex_lock(&SEC_MUTEX);
        ENTRY_PAUSED = false;
        pthread_cond_broadcast(&SEC_COND);
        pthread_mutex_unlock(&SEC_MUTEX);

        if (sem_operation(MUSEUM_SEMID, SEM_MUSEUM_SHM, SEM_WAIT) == SUCCESS) {
            MuseumData* museum = __sec_attach_shm();
            if (museum != NULL) {
                museum->is_entry_blocked = false;
                __sec_detach_shm(museum);
            }
            sem_operation(MUSEUM_SEMID, SEM_MUSEUM_SHM, SEM_SIGNAL);
        }
        log_console(WHO__SECURITY, ACTION__RESUMED, LOCATION__SECURITY_STATION, REASON__NONE);
    }

    if (GOT_EVAC_SIG) {
        GOT_EVAC_SIG = 0;
        pthread_mutex_lock(&SEC_MUTEX);
        SECURITY_OPEN = 0;
        ENTRY_PAUSED = true;
        pthread_cond_broadcast(&SEC_COND);
        pthread_mutex_unlock(&SEC_MUTEX);

        if (sem_operation(MUSEUM_SEMID, SEM_MUSEUM_SHM, SEM_WAIT) == SUCCESS) {
            MuseumData* museum = __sec_attach_shm();
            if (museum != NULL) {
                museum->is_evacuating = true;
                museum->is_entry_blocked = true;
                __sec_detach_shm(museum);
            }
            sem_operation(MUSEUM_SEMID, SEM_MUSEUM_SHM, SEM_SIGNAL);
        }
        log_console(WHO__SECURITY, ACTION__EVACUATING, LOCATION__SECURITY_STATION, REASON__EVACUATION);
        __notify_director_if_evacuated();
    }
}

// -------------------- Reguly stanowisk kontroli (plec i max 5 przepuszczen) --------------------

static inline int __req_party_size(const SecurityMsq* v) {
    // Dorosly z dzieckiem (<10 r.z.) zajmuje 2 miejsca (nie 1)
    return v->has_child ? 2 : 1;
}

static inline bool __visitor_matches_station(const SecurityMsq* v, int station_id) {
    // Dzieci ponizej 10 r.z. nie podlegaja regule tej samej plci
    if (v->age < CHILD_ACCOMPANY_MAX_AGE) {
        return true;
    }
    if (STATION_ADULT_COUNT[station_id] == 0 || STATION_GENDER[station_id] == -1) {
        return true;
    }
    return STATION_GENDER[station_id] == (v->is_male ? 1 : 0);
}

// Zwraca indeks wybranego zwiedzajacego (wywolane pod SEC_MUTEX)
static inline int __pick_next_visitor_locked(int station_id) {
    if (SEC_QUEUE_LEN == 0) return -1;

    // 1. Sprawdz pierwsza osobe w kolejce (uwzgledniajac dziecko jako druga osobe)
    if (STATION_COUNT[station_id] + __req_party_size(&SEC_QUEUE[0].req) <= SECURITY_MAX_PER_STATION_CFG &&
        __visitor_matches_station(&SEC_QUEUE[0].req, station_id)) {
        return 0;
    }

    // 2. Pierwsza osoba moze przepuscic maksymalnie 5 innych osob
    if (SEC_QUEUE[0].skipped_count >= SECURITY_MAX_QUEUE_SKIP_CFG) {
        return -1;
    }

    for (int i = 1; i < SEC_QUEUE_LEN; i++) {
        if (STATION_COUNT[station_id] + __req_party_size(&SEC_QUEUE[i].req) <= SECURITY_MAX_PER_STATION_CFG &&
            __visitor_matches_station(&SEC_QUEUE[i].req, station_id)) {
            for (int j = 0; j < i; j++) {
                SEC_QUEUE[j].skipped_count++;
            }
            return i;
        }
    }

    return -1;
}

static inline SecurityMsq __remove_queue_item_locked(int idx) {
    SecurityMsq item = SEC_QUEUE[idx].req;
    for (int i = idx; i < SEC_QUEUE_LEN - 1; i++) {
        SEC_QUEUE[i] = SEC_QUEUE[i + 1];
    }
    SEC_QUEUE_LEN--;
    return item;
}

static inline int __evaluate_visitor_security(const SecurityMsq* req) {
    bool blocked = false;
    bool evac = false;
    int visitors_count = 0;

    if (sem_operation(MUSEUM_SEMID, SEM_MUSEUM_SHM, SEM_WAIT) == SUCCESS) {
        MuseumData* museum = __sec_attach_shm();
        if (museum != NULL) {
            blocked = museum->is_entry_blocked;
            evac = museum->is_evacuating;
            visitors_count = museum->visitors_count;
            __sec_detach_shm(museum);
        }
        sem_operation(MUSEUM_SEMID, SEM_MUSEUM_SHM, SEM_SIGNAL);
    }

    if (blocked || evac || ENTRY_PAUSED) {
        return MSQ_SECURITY_REJECT_BLOCKED;
    }
    if (!req->has_ticket) {
        return MSQ_SECURITY_REJECT_NO_TICKET;
    }
    if (req->has_dangerous_item) {
        return MSQ_SECURITY_REJECT_DANGER;
    }
    if (req->bag_x > BAG_MAX_X || req->bag_y > BAG_MAX_Y || req->bag_z > BAG_MAX_Z) {
        return MSQ_SECURITY_REJECT_BAG;
    }
    if (visitors_count + __req_party_size(req) > MUSEUM_MAX_CAPACITY) {
        return MSQ_SECURITY_REJECT_FULL;
    }
    return MSQ_SECURITY_PASS;
}

static inline void __record_security_result(int decision, int party_size) {
    int entered = 0, rejected = 0, left = 0;

    if (sem_operation(MUSEUM_SEMID, SEM_MUSEUM_SHM, SEM_WAIT) == SUCCESS) {
        MuseumData* museum = __sec_attach_shm();
        if (museum != NULL) {
            if (decision == MSQ_SECURITY_PASS) {
                museum->entered_count += party_size;
            } else {
                museum->rejected_count += party_size;
            }
            entered = museum->entered_count;
            rejected = museum->rejected_count;
            left = museum->left_count;
            __sec_detach_shm(museum);
        }
        sem_operation(MUSEUM_SEMID, SEM_MUSEUM_SHM, SEM_SIGNAL);
    }

    __report_to_cashier(entered, rejected, left);
}

static inline void* __security_station_worker(void* arg) {
    int station_id = ((StationWorkerArg*)arg)->station_id;

    while (true) {
        pthread_mutex_lock(&SEC_MUTEX);

        int pick = -1;
        while (SECURITY_OPEN && (ENTRY_PAUSED || (pick = __pick_next_visitor_locked(station_id)) == -1)) {
            pthread_cond_wait(&SEC_COND, &SEC_MUTEX);
        }

        if (!SECURITY_OPEN) {
            pthread_mutex_unlock(&SEC_MUTEX);
            break;
        }

        SecurityMsq req = __remove_queue_item_locked(pick);
        int party_size = __req_party_size(&req);

        STATION_COUNT[station_id] += party_size;
        if (req.age >= CHILD_ACCOMPANY_MAX_AGE) {
            STATION_ADULT_COUNT[station_id]++;
            STATION_GENDER[station_id] = req.is_male ? 1 : 0;
        }
        pthread_mutex_unlock(&SEC_MUTEX);

        __sync_station_to_shm(station_id);

        // Symulacja czasu kontroli (rownolegle max 3 osoby na stanowisku)
        imitate_time(1);

        int decision = __evaluate_visitor_security(&req);
        __record_security_result(decision, party_size);

        SecurityMsq response = req;
        response.mtype = pid_to_mtype(req.visitor_pid);
        response.status = decision;

        if (msgsnd(SECURITY_MSQID, &response, sizeof(SecurityMsq) - sizeof(long), 0) == FAILURE) {
            if (errno != EINTR && errno != EIDRM && errno != EINVAL) {
                perror("security-msgsnd-response");
            }
        }

        if (decision == MSQ_SECURITY_REJECT_BAG) {
            log_console(WHO__SECURITY, ACTION__REJECTED, LOCATION__SECURITY_STATION, REASON__OVERSIZED_BAGGAGE);
        } else if (decision == MSQ_SECURITY_REJECT_DANGER) {
            log_console(WHO__SECURITY, ACTION__REJECTED, LOCATION__SECURITY_STATION, REASON__DANGEROUS_ITEM);
        } else if (decision == MSQ_SECURITY_REJECT_NO_TICKET) {
            log_console(WHO__SECURITY, ACTION__REJECTED, LOCATION__SECURITY_STATION, REASON__NO_TICKET);
        } else if (decision == MSQ_SECURITY_REJECT_FULL) {
            log_console(WHO__SECURITY, ACTION__REJECTED, LOCATION__SECURITY_STATION, REASON__NOT_ENOUGH_SPACE);
        } else if (decision == MSQ_SECURITY_REJECT_BLOCKED) {
            log_console(WHO__SECURITY, ACTION__REJECTED, LOCATION__SECURITY_STATION, REASON__PAUSED_BY_DIRECTOR);
        }

        pthread_mutex_lock(&SEC_MUTEX);
        STATION_COUNT[station_id] -= party_size;
        if (STATION_COUNT[station_id] < 0) STATION_COUNT[station_id] = 0;
        if (req.age >= CHILD_ACCOMPANY_MAX_AGE) {
            STATION_ADULT_COUNT[station_id]--;
            if (STATION_ADULT_COUNT[station_id] == 0) {
                STATION_GENDER[station_id] = -1;
            }
        }
        pthread_cond_broadcast(&SEC_COND);
        pthread_mutex_unlock(&SEC_MUTEX);

        __sync_station_to_shm(station_id);
    }

    return NULL;
}

static inline void __drain_queue_on_evacuation(void) {
    pthread_mutex_lock(&SEC_MUTEX);
    while (SEC_QUEUE_LEN > 0) {
        SecurityMsq req = __remove_queue_item_locked(0);
        pthread_mutex_unlock(&SEC_MUTEX);

        __record_security_result(MSQ_SECURITY_REJECT_BLOCKED, __req_party_size(&req));

        SecurityMsq response = req;
        response.mtype = pid_to_mtype(req.visitor_pid);
        response.status = MSQ_SECURITY_REJECT_BLOCKED;
        if (msgsnd(SECURITY_MSQID, &response, sizeof(SecurityMsq) - sizeof(long), IPC_NOWAIT) == FAILURE) {
            if (errno != EAGAIN && errno != EIDRM && errno != EINVAL) {
                perror("security-msgsnd-drain");
            }
        }

        pthread_mutex_lock(&SEC_MUTEX);
    }
    pthread_mutex_unlock(&SEC_MUTEX);
}

// -------------------- Logika Glowna Ochrony --------------------

static inline void run_security(void) {
    setup_security();

    int total_workers = SECURITY_STATIONS_COUNT_CFG * SECURITY_MAX_PER_STATION_CFG;
    pthread_t workers[SECURITY_STATIONS_COUNT * SECURITY_MAX_PER_STATION];
    StationWorkerArg args[SECURITY_STATIONS_COUNT * SECURITY_MAX_PER_STATION];

    int w = 0;
    for (int s = 0; s < SECURITY_STATIONS_COUNT_CFG; s++) {
        for (int slot = 0; slot < SECURITY_MAX_PER_STATION_CFG; slot++) {
            args[w].station_id = s;
            workers[w] = new_thread(__security_station_worker, &args[w]);
            w++;
        }
    }

    log_console(WHO__SECURITY, ACTION__OPENED, LOCATION__SECURITY_STATION, REASON__NONE);

    while (SECURITY_OPEN) {
        __process_pending_signals();
        if (!SECURITY_OPEN) break;

        SecurityMsq sec_msg;
        // Odbior zadan CHECK (1) i LEAVE (2), bez przejmowania odpowiedzi kierowanych do PID
        if (msgrcv(SECURITY_MSQID, &sec_msg, sizeof(SecurityMsq) - sizeof(long), -MSQ_SECURITY_LEAVE, 0) == FAILURE) {
            if (errno == EINTR) {
                __process_pending_signals();
                continue;
            }
            perror("security-msgrcv");
            break;
        }

        __process_pending_signals();

        if (sec_msg.mtype == MSQ_SECURITY_LEAVE) {
            int entered = 0, rejected = 0, left = 0;
            int party_size = __req_party_size(&sec_msg);
            if (sem_operation(MUSEUM_SEMID, SEM_MUSEUM_SHM, SEM_WAIT) == SUCCESS) {
                MuseumData* museum = __sec_attach_shm();
                if (museum != NULL) {
                    museum->left_count += party_size;
                    entered = museum->entered_count;
                    rejected = museum->rejected_count;
                    left = museum->left_count;
                    __sec_detach_shm(museum);
                }
                sem_operation(MUSEUM_SEMID, SEM_MUSEUM_SHM, SEM_SIGNAL);
            }
            __report_to_cashier(entered, rejected, left);
            log_console(WHO__SECURITY, ACTION__LEFT, LOCATION__SECURITY_STATION, REASON__NONE);
            __notify_director_if_evacuated();
        }
        else if (sec_msg.mtype == MSQ_SECURITY_CHECK) {
            pthread_mutex_lock(&SEC_MUTEX);
            if (SEC_QUEUE_LEN < SECURITY_QUEUE_CAPACITY && SECURITY_OPEN) {
                SEC_QUEUE[SEC_QUEUE_LEN].req = sec_msg;
                SEC_QUEUE[SEC_QUEUE_LEN].skipped_count = 0;
                SEC_QUEUE_LEN++;
                pthread_cond_broadcast(&SEC_COND);
                pthread_mutex_unlock(&SEC_MUTEX);
            } else {
                pthread_mutex_unlock(&SEC_MUTEX);
                __record_security_result(MSQ_SECURITY_REJECT_FULL, __req_party_size(&sec_msg));
                SecurityMsq response = sec_msg;
                response.mtype = pid_to_mtype(sec_msg.visitor_pid);
                response.status = MSQ_SECURITY_REJECT_FULL;
                msgsnd(SECURITY_MSQID, &response, sizeof(SecurityMsq) - sizeof(long), IPC_NOWAIT);
            }
        }
    }

    __process_pending_signals();
    pthread_mutex_lock(&SEC_MUTEX);
    SECURITY_OPEN = 0;
    pthread_cond_broadcast(&SEC_COND);
    pthread_mutex_unlock(&SEC_MUTEX);

    for (int i = 0; i < total_workers; i++) {
        pthread_join(workers[i], NULL);
    }
    __drain_queue_on_evacuation();
    __notify_director_if_evacuated();

    log_console(WHO__SECURITY, ACTION__CLOSED, LOCATION__SECURITY_STATION, REASON__MUSEUM_CLOSED);
    exit(EXIT_SUCCESS);
}
