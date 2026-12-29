#pragma once

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <unistd.h>
#include <errno.h>
#include <signal.h>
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

// -------------------- Zmienne lokalne procesu Kasjera --------------------

static volatile sig_atomic_t CASH_OPEN = 1;
static int CASH_MSQID = -1;
static int MUSEUM_SEMID = -1;
static int MUSEUM_SHMID = -1;

// Lokalny bilans zgloszen otrzymanych od kontroli bezpieczenstwa
static int CASHIER_KNOWN_ENTERED = 0;
static int CASHIER_KNOWN_REJECTED = 0;
static int CASHIER_KNOWN_LEFT = 0;

// -------------------- Obsluga sygnalow --------------------

static inline void __evacuate_cashier_handler(int sig) {
    (void)sig;
    CASH_OPEN = 0;
}

static inline void __set_cashier_signal_handlers(void) {
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = __evacuate_cashier_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;

    if (sigaction(SIG_EVACUATE, &sa, NULL) == FAILURE) {
        perror("cashier-sigaction");
        exit(EXIT_FAILURE);
    }
}

// -------------------- Dostep do IPC i Setup --------------------

static inline void __access_cashier_ipcs(void) {
    key_t key_cash = get_ipc_key(KEY_CASH_MSQ);
    if ((CASH_MSQID = msgget(key_cash, 0600)) == FAILURE) {
        perror("cashier-msgget-cash");
        exit(EXIT_FAILURE);
    }

    key_t key_sem = get_ipc_key(KEY_MUSEUM_SEM);
    if ((MUSEUM_SEMID = semget(key_sem, SEM_MUSEUM_NUM, 0600)) == FAILURE) {
        perror("cashier-semget-museum");
        exit(EXIT_FAILURE);
    }

    key_t key_shm = get_ipc_key(KEY_MUSEUM_SHM);
    if ((MUSEUM_SHMID = shmget(key_shm, sizeof(MuseumData), 0600)) == FAILURE) {
        perror("cashier-shmget-museum");
        exit(EXIT_FAILURE);
    }
}

static inline void setup_cashier(void) {
    srand((unsigned int)getpid());
    set_config_vars();
    __set_cashier_signal_handlers();
    __access_cashier_ipcs();
    CASH_OPEN = 1;
}

// -------------------- Statystyki biletow Muzeum --------------------

static inline MuseumData* __attach_museum_shm(void) {
    MuseumData* museum = (MuseumData*)shmat(MUSEUM_SHMID, NULL, 0);
    if (museum == (void*)-1) {
        perror("cashier-shmat");
        return NULL;
    }
    return museum;
}

static inline void __detach_museum_shm(MuseumData* museum) {
    if (shmdt(museum) == FAILURE) {
        perror("cashier-shmdt");
    }
}

static inline void cashier_record_ticket_sale(int price) {
    if (sem_operation(MUSEUM_SEMID, SEM_MUSEUM_SHM, SEM_WAIT) == FAILURE) return;

    MuseumData* museum = __attach_museum_shm();
    if (museum != NULL) {
        museum->tickets_sold_today++;
        museum->revenue_pln += price;
        __detach_museum_shm(museum);
    }

    sem_operation(MUSEUM_SEMID, SEM_MUSEUM_SHM, SEM_SIGNAL);
}

static inline void cashier_record_free_reservation(void) {
    if (sem_operation(MUSEUM_SEMID, SEM_MUSEUM_SHM, SEM_WAIT) == FAILURE) return;

    MuseumData* museum = __attach_museum_shm();
    if (museum != NULL) {
        museum->tickets_reserved_today++;
        __detach_museum_shm(museum);
    }

    sem_operation(MUSEUM_SEMID, SEM_MUSEUM_SHM, SEM_SIGNAL);
}

static inline void cashier_record_ticket_refund(int price) {
    if (sem_operation(MUSEUM_SEMID, SEM_MUSEUM_SHM, SEM_WAIT) == FAILURE) return;

    MuseumData* museum = __attach_museum_shm();
    if (museum != NULL) {
        museum->returned_tickets++;
        if (museum->tickets_sold_today > 0) {
            museum->tickets_sold_today--;
        }
        museum->revenue_pln -= price;
        if (museum->revenue_pln < 0) {
            museum->revenue_pln = 0;
        }
        __detach_museum_shm(museum);
    }

    sem_operation(MUSEUM_SEMID, SEM_MUSEUM_SHM, SEM_SIGNAL);
}

static inline void __send_cash_reply(CashMsq* reply) {
    reply->mtype = pid_to_mtype(reply->visitor_pid);
    if (msgsnd(CASH_MSQID, reply, sizeof(CashMsq) - sizeof(long), 0) == FAILURE) {
        if (errno != EINTR) {
            perror("cashier-msgsnd-reply");
        }
    }
}

// -------------------- Logika Glowna Kasjera --------------------

static inline void run_cashier(void) {
    setup_cashier();

    log_console(WHO__CASHIER, ACTION__OPENED, LOCATION__CASH_QUEUE, REASON__NONE);

    while (CASH_OPEN) {
        CashMsq cash_msg;

        // Odbior wylacznie zadan dla kasy (mtype <= MSQ_CASH_SECURITY_REPORT)
        if (msgrcv(CASH_MSQID, &cash_msg, sizeof(CashMsq) - sizeof(long), -MSQ_CASH_SECURITY_REPORT, 0) == FAILURE) {
            if (errno == EINTR) {
                continue;
            }
            perror("cashier-msgrcv");
            exit(EXIT_FAILURE);
        }

        if (cash_msg.mtype == MSQ_CASH_BUY || cash_msg.mtype == MSQ_CASH_RESERVE) {
            bool free_eligible = is_eligible_for_free_ticket(
                cash_msg.age,
                cash_msg.is_eea,
                cash_msg.is_free_evening
            );

            if (free_eligible) {
                if (cash_msg.is_online_reservation) {
                    cashier_record_free_reservation();
                    cash_msg.price = 0;
                    cash_msg.status = MSQ_CASH_TICKET;
                    log_console(WHO__CASHIER, ACTION__RESERVED_FREE, LOCATION__CASH_QUEUE, REASON__FREE_ONLINE_RES);
                } else {
                    cash_msg.price = 0;
                    cash_msg.status = MSQ_CASH_NO_RESERVATION;
                    log_console(WHO__CASHIER, ACTION__REJECTED, LOCATION__CASH_QUEUE, REASON__NO_ONLINE_RES);
                }
                __send_cash_reply(&cash_msg);
            } else {
                // Bilet standardowy: 22 PLN (EOG) lub 32 PLN (spoza EOG)
                int price = cash_msg.is_eea ? TICKET_PRICE_EEA_CFG : TICKET_PRICE_NON_EEA_CFG;

                log_console(WHO__CASHIER, ACTION__RECEIVED_PAY, LOCATION__CASH_QUEUE, REASON__NONE);
                imitate_time(rand_int(CASHIER_MIN_PAYMENT_TIME, CASHIER_MAX_PAYMENT_TIME));

                cashier_record_ticket_sale(price);

                cash_msg.price = price;
                cash_msg.status = MSQ_CASH_TICKET;
                __send_cash_reply(&cash_msg);
            }
        }
        else if (cash_msg.mtype == MSQ_CASH_REFUND) {
            // Zwrot przysluguje TYLKO za platny bilet odrzucony z powodu zbyt duzego bagazu
            if (cash_msg.price > 0 && cash_msg.status == MSQ_SECURITY_REJECT_BAG) {
                imitate_time(1);
                cashier_record_ticket_refund(cash_msg.price);
                cash_msg.status = MSQ_CASH_REFUND_OK;
                log_console(WHO__CASHIER, ACTION__REFUNDED, LOCATION__CASH_QUEUE, REASON__OVERSIZED_BAGGAGE);
            } else {
                cash_msg.status = MSQ_CASH_REFUND_DENIED;
                log_console(WHO__CASHIER, ACTION__REJECTED, LOCATION__CASH_QUEUE, REASON__NONE);
            }
            __send_cash_reply(&cash_msg);
        }
        else if (cash_msg.mtype == MSQ_CASH_SECURITY_REPORT) {
            CASHIER_KNOWN_ENTERED = cash_msg.report_entered;
            CASHIER_KNOWN_REJECTED = cash_msg.report_rejected;
            CASHIER_KNOWN_LEFT = cash_msg.report_left;
            log_console(WHO__CASHIER, ACTION__REPORTED, LOCATION__CASH_QUEUE, REASON__NONE);
        }
    }

    log_console(WHO__CASHIER, ACTION__CLOSED, LOCATION__CASH_QUEUE, REASON__MUSEUM_CLOSED);
    exit(EXIT_SUCCESS);
}
