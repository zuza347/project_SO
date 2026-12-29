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

#include "low.h"
#include "global.h"
#include "loggin.h"
#include "config.h"
#include "random.h"

// -------------------- Struktura Zwiedzajacego --------------------

typedef struct {
    int age;                  // Wiek zwiedzajacego (10..100 lat; dzieci 1..9 przez child_age)
    bool is_male;             // Plec (true=M, false=K) - wymagana na kontroli (max 3 osoby tej samej plci)
    bool is_vip;              // VIP (omija kolejke do kasy, ale nadal przechodzi kontrole)
    bool is_eea;              // Obywatel/rezydent UE/EOG (bilet 22 PLN zamiast 32 PLN; darmowy do 26 r.z.)
    bool is_online_reservation; // Czy ma wczesniejsza rezerwacje darmowego slotu online (~1%)
    bool is_free_evening;     // Czy trafil na darmowy wieczor (1. piatek mies., poza VII/VIII, 18:00-21:45)
    int arrival_time;         // Godzina przyjscia w minutach od polnocy (np. 540 = 09:00)
    bool has_ticket;          // Czy posiada wazny bilet / rezerwacje na wejscie
    int ticket_price;         // Cena biletu w PLN (0 = darmowy/VIP, 22 = EOG, 32 = spoza EOG)
    int bag_x, bag_y, bag_z;  // Wymiary bagazu podrecznego w cm (max 55x35x20)
    bool has_dangerous_item;  // Czy ma przedmiot niebezpieczny (odrzucenie BEZ zwrotu biletu)
    int child_age;            // Wiek dziecka pod opieka: 0 = brak, 1..9 = dziecko (<10 r.z.)
} Visitor;

// -------------------- Zmienne lokalne procesu --------------------

static Visitor visitor;
static volatile sig_atomic_t VISITOR_EVACUATING = 0;

static int CASH_MSQID = -1;
static int SECURITY_MSQID = -1;
static int MUSEUM_SEMID = -1;
static int MUSEUM_SHMID = -1;

// -------------------- Obsluga sygnalow --------------------

static inline void __evacuate_visitor_handler(int sig) {
    (void)sig;
    VISITOR_EVACUATING = 1;
}

static inline void __set_visitor_signal_handlers(void) {
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = __evacuate_visitor_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;

    if (sigaction(SIG_EVACUATE, &sa, NULL) == FAILURE) {
        perror("visitor-sigaction");
        exit(EXIT_FAILURE);
    }
}

// -------------------- Pomocnicze funkcje losowania i logow --------------------

static inline bool rand_percent(int perc) {
    return (rand_int(1, 100) <= perc);
}

static inline int visitor_party_size(void) {
    // Dorosly z dzieckiem (<10 r.z.) to 2 osoby w muzeum i na kontroli
    return (visitor.child_age > 0) ? 2 : 1;
}

static inline char* child_get_data(void) {
    char* data = (char*)malloc(FILE_SIZE);
    if (!data) return NULL;
    snprintf(data, FILE_SIZE, "| age: %d (<10) |", visitor.child_age);
    return data;
}

static inline char* visitor_get_data(void) {
    char* data = (char*)malloc(FILE_SIZE);
    if (!data) return NULL;

    snprintf(data, FILE_SIZE,
             "| time: %02d:%02d | age: %d | gender: %s | vip: %s | eea: %s | online_res: %s | bag: %dx%dx%d | danger: %s | child_age: %d |",
             visitor.arrival_time / 60, visitor.arrival_time % 60,
             visitor.age,
             visitor.is_male ? "M" : "F",
             visitor.is_vip ? "yes" : "no",
             visitor.is_eea ? "yes" : "no",
             visitor.is_online_reservation ? "yes" : "no",
             visitor.bag_x, visitor.bag_y, visitor.bag_z,
             visitor.has_dangerous_item ? "yes" : "no",
             visitor.child_age);

    return data;
}

// -------------------- Dostep do IPC i Setup --------------------

static inline void __access_visitor_ipcs(void) {
    key_t key_cash = get_ipc_key(KEY_CASH_MSQ);
    if ((CASH_MSQID = msgget(key_cash, 0600)) == FAILURE) {
        perror("visitor-msgget-cash");
        exit(EXIT_FAILURE);
    }

    key_t key_sec = get_ipc_key(KEY_SECURITY_MSQ);
    if ((SECURITY_MSQID = msgget(key_sec, 0600)) == FAILURE) {
        perror("visitor-msgget-security");
        exit(EXIT_FAILURE);
    }

    key_t key_sem = get_ipc_key(KEY_MUSEUM_SEM);
    if ((MUSEUM_SEMID = semget(key_sem, SEM_MUSEUM_NUM, 0600)) == FAILURE) {
        perror("visitor-semget-museum");
        exit(EXIT_FAILURE);
    }

    key_t key_shm = get_ipc_key(KEY_MUSEUM_SHM);
    if ((MUSEUM_SHMID = shmget(key_shm, sizeof(MuseumData), 0600)) == FAILURE) {
        perror("visitor-shmget-museum");
        exit(EXIT_FAILURE);
    }
}

static inline void setup_visitor(void) {
    srand((unsigned int)(time(NULL) ^ getpid()));
    set_config_vars();
    __set_visitor_signal_handlers();
    __access_visitor_ipcs();
    VISITOR_EVACUATING = 0;
}

// -------------------- Etapy wizyty Zwiedzajacego --------------------

static inline void visitor_set_data(void) {
    memset(&visitor, 0, sizeof(visitor));

    int close_today = museum_close_time_for_day(
        MUSEUM_MONTH, MUSEUM_DAY, MUSEUM_DAY_OF_WEEK,
        MUSEUM_CLOSE_TIME, MUSEUM_NOCTURNE_CLOSE_TIME, MUSEUM_FREE_EVENING_CLOSE_TIME
    );
    int max_time = (close_today > TIME_END) ? close_today : TIME_END;

    visitor.arrival_time = rand_int(TIME_START, max_time);
    visitor.age = rand_int(VISITOR_MIN_AGE, VISITOR_MAX_AGE);
    visitor.is_male = rand_percent(VISITOR_MALE_PERC);
    visitor.is_vip = rand_percent(VISITOR_VIP_PERC);
    visitor.is_eea = rand_percent(VISITOR_EEA_PERC);
    visitor.is_online_reservation = rand_percent(VISITOR_ONLINE_RES_PERC);
    visitor.is_free_evening = is_free_evening_slot(
        MUSEUM_MONTH, MUSEUM_DAY, MUSEUM_DAY_OF_WEEK, visitor.arrival_time
    );
    visitor.has_dangerous_item = rand_percent(VISITOR_DANGEROUS_ITEM_PERC);

    if (rand_percent(VISITOR_OVERSIZED_BAG_PERC)) {
        visitor.bag_x = BAG_MAX_X + rand_int(1, 20);
        visitor.bag_y = BAG_MAX_Y + rand_int(0, 15);
        visitor.bag_z = BAG_MAX_Z + rand_int(0, 10);
    } else {
        visitor.bag_x = rand_int(10, BAG_MAX_X);
        visitor.bag_y = rand_int(10, BAG_MAX_Y);
        visitor.bag_z = rand_int(5, BAG_MAX_Z);
    }

    // Dzieci ponizej 10 r.z. wchodza pod opieka osoby doroslej (>=18 lat)
    if (visitor.age >= 18 && rand_percent(VISITOR_HAS_CHILD_PERC)) {
        visitor.child_age = rand_int(CHILD_MIN_AGE, CHILD_MAX_AGE);
        log_console_with_data(WHO__CHILD, ACTION__ENTERED, LOCATION__MUSEUM, REASON__NONE, child_get_data);
    }

    log_console_with_data(WHO__VISITOR, ACTION__ENTERED, LOCATION__MUSEUM, REASON__NONE, visitor_get_data);
}

static inline bool visitor_check_opening_hours(void) {
    // Sprawdzenie dnia tygodnia, swiat (1 I, 1 V, 25 XII) oraz reguly 30 min przed zamknieciem
    if (!is_entry_allowed_at_time(
            MUSEUM_MONTH, MUSEUM_DAY, MUSEUM_DAY_OF_WEEK, visitor.arrival_time,
            MUSEUM_OPEN_TIME, MUSEUM_CLOSE_TIME, MUSEUM_NOCTURNE_CLOSE_TIME,
            MUSEUM_FREE_EVENING_CLOSE_TIME, MUSEUM_EXIT_BEFORE_CLOSE_MIN)) {
        log_console(WHO__VISITOR, ACTION__REJECTED, LOCATION__MUSEUM, REASON__MUSEUM_CLOSED);
        return false;
    }
    return true;
}

static inline bool visitor_enter_cash_queue(void) {
    // Osoby VIP omijaja kolejke do kasy, ale rezerwacja jest zapisywana w SHM
    if (visitor.is_vip) {
        visitor.has_ticket = true;
        visitor.ticket_price = 0;

        if (sem_operation(MUSEUM_SEMID, SEM_MUSEUM_SHM, SEM_WAIT) == SUCCESS) {
            MuseumData* museum = (MuseumData*)shmat(MUSEUM_SHMID, NULL, 0);
            if (museum == (void*)-1) {
                perror("visitor-shmat-vip");
            } else {
                museum->tickets_reserved_today += visitor_party_size();
                if (shmdt(museum) == FAILURE) {
                    perror("visitor-shmdt-vip");
                }
            }
            sem_operation(MUSEUM_SEMID, SEM_MUSEUM_SHM, SEM_SIGNAL);
        }

        log_console(WHO__VISITOR, ACTION__LEFT, LOCATION__CASH_QUEUE, REASON__VIP);
        return true;
    }

    log_console(WHO__VISITOR, ACTION__ENTERED, LOCATION__CASH_QUEUE, REASON__NONE);

    bool free_eligible = is_eligible_for_free_ticket(
        visitor.age, visitor.is_eea, visitor.is_free_evening
    );

    CashMsq cash_msg;
    memset(&cash_msg, 0, sizeof(cash_msg));
    cash_msg.mtype = free_eligible ? MSQ_CASH_RESERVE : MSQ_CASH_BUY;
    cash_msg.visitor_pid = getpid();
    cash_msg.age = visitor.age;
    cash_msg.is_eea = visitor.is_eea;
    cash_msg.is_online_reservation = visitor.is_online_reservation;
    cash_msg.is_free_evening = visitor.is_free_evening;

    if (msgsnd(CASH_MSQID, &cash_msg, sizeof(CashMsq) - sizeof(long), 0) == FAILURE) {
        perror("visitor-msgsnd-cash");
        return false;
    }

    if (!free_eligible) {
        log_console(WHO__VISITOR, ACTION__PAID, LOCATION__CASH_QUEUE, REASON__NONE);
    }

    if (msgrcv(CASH_MSQID, &cash_msg, sizeof(CashMsq) - sizeof(long), pid_to_mtype(getpid()), 0) == FAILURE) {
        if (errno != EINTR) {
            perror("visitor-msgrcv-cash-reply");
        }
        return false;
    }

    if (cash_msg.status == MSQ_CASH_TICKET) {
        visitor.has_ticket = true;
        visitor.ticket_price = cash_msg.price;

        log_console(WHO__VISITOR, ACTION__RECEIVED_TICKET, LOCATION__CASH_QUEUE,
                    (visitor.ticket_price == 0) ? REASON__FREE_ONLINE_RES : REASON__PAYMENT_FINISHED);
        log_console(WHO__VISITOR, ACTION__LEFT, LOCATION__CASH_QUEUE, REASON__PAYMENT_FINISHED);
        return true;
    }

    log_console(WHO__VISITOR, ACTION__REJECTED, LOCATION__CASH_QUEUE, REASON__NO_ONLINE_RES);
    return false;
}

static inline int visitor_pass_security(void) {
    log_console(WHO__VISITOR, ACTION__ENTERED, LOCATION__SECURITY_STATION, REASON__NONE);

    SecurityMsq sec_msg;
    memset(&sec_msg, 0, sizeof(sec_msg));
    sec_msg.mtype = MSQ_SECURITY_CHECK;
    sec_msg.visitor_pid = getpid();
    sec_msg.age = visitor.age;
    sec_msg.is_male = visitor.is_male;
    sec_msg.is_vip = visitor.is_vip;
    sec_msg.has_child = (visitor.child_age > 0);
    sec_msg.has_ticket = visitor.has_ticket;
    sec_msg.is_free_ticket = (visitor.has_ticket && visitor.ticket_price == 0);
    sec_msg.has_dangerous_item = visitor.has_dangerous_item;
    sec_msg.bag_x = visitor.bag_x;
    sec_msg.bag_y = visitor.bag_y;
    sec_msg.bag_z = visitor.bag_z;

    if (msgsnd(SECURITY_MSQID, &sec_msg, sizeof(SecurityMsq) - sizeof(long), 0) == FAILURE) {
        perror("visitor-msgsnd-security");
        return MSQ_SECURITY_REJECT_BLOCKED;
    }

    if (msgrcv(SECURITY_MSQID, &sec_msg, sizeof(SecurityMsq) - sizeof(long), pid_to_mtype(getpid()), 0) == FAILURE) {
        if (errno != EINTR) {
            perror("visitor-msgrcv-security-response");
        }
        return MSQ_SECURITY_REJECT_BLOCKED;
    }

    if (sec_msg.status != MSQ_SECURITY_PASS) {
        int reason = REASON__NONE;
        if (sec_msg.status == MSQ_SECURITY_REJECT_BAG) reason = REASON__OVERSIZED_BAGGAGE;
        else if (sec_msg.status == MSQ_SECURITY_REJECT_DANGER) reason = REASON__DANGEROUS_ITEM;
        else if (sec_msg.status == MSQ_SECURITY_REJECT_NO_TICKET) reason = REASON__NO_TICKET;
        else if (sec_msg.status == MSQ_SECURITY_REJECT_FULL) reason = REASON__NOT_ENOUGH_SPACE;
        else if (sec_msg.status == MSQ_SECURITY_REJECT_BLOCKED) reason = REASON__PAUSED_BY_DIRECTOR;

        log_console(WHO__VISITOR, ACTION__LEFT, LOCATION__SECURITY_STATION, reason);
    }

    return sec_msg.status;
}

static inline bool visitor_try_refund(int security_status) {
    // Zwrot przysluguje TYLKO za platny bilet odrzucony z powodu zbyt duzego bagazu
    if (security_status != MSQ_SECURITY_REJECT_BAG || !visitor.has_ticket || visitor.ticket_price <= 0) {
        return false;
    }

    CashMsq cash_msg;
    memset(&cash_msg, 0, sizeof(cash_msg));
    cash_msg.mtype = MSQ_CASH_REFUND;
    cash_msg.visitor_pid = getpid();
    cash_msg.price = visitor.ticket_price;
    cash_msg.status = security_status;

    if (msgsnd(CASH_MSQID, &cash_msg, sizeof(CashMsq) - sizeof(long), 0) == FAILURE) {
        perror("visitor-msgsnd-refund");
        return false;
    }

    if (msgrcv(CASH_MSQID, &cash_msg, sizeof(CashMsq) - sizeof(long), pid_to_mtype(getpid()), 0) == FAILURE) {
        if (errno != EINTR) {
            perror("visitor-msgrcv-refund");
        }
        return false;
    }

    if (cash_msg.status == MSQ_CASH_REFUND_OK) {
        visitor.has_ticket = false;
        log_console(WHO__VISITOR, ACTION__REFUNDED, LOCATION__CASH_QUEUE, REASON__OVERSIZED_BAGGAGE);
        return true;
    }
    return false;
}

static inline bool visitor_enter_exhibition(void) {
    bool entered = false;
    int party_size = visitor_party_size();

    if (sem_operation(MUSEUM_SEMID, SEM_MUSEUM_SHM, SEM_WAIT) == FAILURE) {
        return false;
    }

    MuseumData* museum = (MuseumData*)shmat(MUSEUM_SHMID, NULL, 0);
    if (museum == (void*)-1) {
        perror("visitor-shmat-enter");
    } else {
        if (!museum->is_entry_blocked && !museum->is_evacuating &&
            museum->visitors_count + party_size <= MUSEUM_MAX_CAPACITY) {
            for (int i = 0; i < MAX_VISITORS_PER_DAY; i++) {
                if (museum->pid_visitors[i] == 0) {
                    museum->pid_visitors[i] = getpid();
                    break;
                }
            }
            museum->visitors_count += party_size;
            entered = true;
        } else {
            // Korekta licznika ochrony przy jednoczesnym zapelnieniu / wstrzymaniu wejscia
            if (museum->entered_count >= party_size) {
                museum->entered_count -= party_size;
            }
            museum->rejected_count += party_size;
        }
        if (shmdt(museum) == FAILURE) {
            perror("visitor-shmdt-enter");
        }
    }

    sem_operation(MUSEUM_SEMID, SEM_MUSEUM_SHM, SEM_SIGNAL);

    if (!entered) {
        log_console(WHO__VISITOR, ACTION__REJECTED, LOCATION__EXHIBITION_HALL, REASON__NOT_ENOUGH_SPACE);
        return false;
    }

    log_console(WHO__VISITOR, ACTION__ENTERED, LOCATION__EXHIBITION_HALL, REASON__NONE);

    if (!VISITOR_EVACUATING) {
        imitate_time(rand_int(VISITOR_MIN_VISIT_TIME, VISITOR_MAX_VISIT_TIME));
    }

    if (sem_operation(MUSEUM_SEMID, SEM_MUSEUM_SHM, SEM_WAIT) == SUCCESS) {
        museum = (MuseumData*)shmat(MUSEUM_SHMID, NULL, 0);
        if (museum == (void*)-1) {
            perror("visitor-shmat-leave");
        } else {
            museum->visitors_count -= party_size;
            if (museum->visitors_count < 0) museum->visitors_count = 0;
            for (int i = 0; i < MAX_VISITORS_PER_DAY; i++) {
                if (museum->pid_visitors[i] == getpid()) {
                    museum->pid_visitors[i] = 0;
                    break;
                }
            }
            if (shmdt(museum) == FAILURE) {
                perror("visitor-shmdt-leave");
            }
        }
        sem_operation(MUSEUM_SEMID, SEM_MUSEUM_SHM, SEM_SIGNAL);
    }

    // Zgloszenie wyjscia do kontroli bezpieczenstwa (rejestracja wychodzacych)
    SecurityMsq leave_msg;
    memset(&leave_msg, 0, sizeof(leave_msg));
    leave_msg.mtype = MSQ_SECURITY_LEAVE;
    leave_msg.visitor_pid = getpid();
    leave_msg.has_child = (visitor.child_age > 0);
    if (msgsnd(SECURITY_MSQID, &leave_msg, sizeof(SecurityMsq) - sizeof(long), IPC_NOWAIT) == FAILURE) {
        if (errno != EAGAIN && errno != EIDRM && errno != EINVAL) {
            perror("visitor-msgsnd-leave");
        }
    }

    log_console(WHO__VISITOR, ACTION__LEFT, LOCATION__EXHIBITION_HALL,
                VISITOR_EVACUATING ? REASON__EVACUATION : REASON__NONE);
    return true;
}

static inline void visitor_leave_museum(void) {
    int reason = VISITOR_EVACUATING ? REASON__EVACUATION : REASON__NONE;
    log_console(WHO__VISITOR, ACTION__LEFT, LOCATION__MUSEUM, reason);
    if (visitor.child_age > 0) {
        log_console(WHO__CHILD, ACTION__LEFT, LOCATION__MUSEUM, reason);
    }
}

static inline void run_visitor(void) {
    setup_visitor();
    visitor_set_data();

    if (!visitor_check_opening_hours()) {
        visitor_leave_museum();
        exit(EXIT_SUCCESS);
    }

    if (!visitor_enter_cash_queue()) {
        visitor_leave_museum();
        exit(EXIT_SUCCESS);
    }

    int sec_status = visitor_pass_security();
    if (sec_status != MSQ_SECURITY_PASS) {
        visitor_try_refund(sec_status);
        visitor_leave_museum();
        exit(EXIT_SUCCESS);
    }

    visitor_enter_exhibition();
    visitor_leave_museum();
    exit(EXIT_SUCCESS);
}
