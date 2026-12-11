#include "cashier.h"

int main(void) {
    setup();

    MSQ_CASH.mtype = MSQ_CASH_BUY;
    MSQ_CASH.mvalue = 0;
    if (msgsnd(CASH_MSQID, &MSQ_CASH, sizeof(MSQ_CASH.mvalue), 0) == FAILURE) {
        perror("cashier-msgsend-open-muzeum");
        exit(EXIT_FAILURE);
    }

    key_t key = get_ipc_key(KEY_MUSEUM_SEM);
    MUSEUM_SEMID = semget(key, SEM_MUSEUM_EUM, 0600);
    if (MUSEUM_SEMID == -1) {
        perror("cashier-semget");
        exit(EXIT_FAILURE);
    }

    sem_operation(MUSEUM_SEMID, SEM_MUSEUM_SHM, SEM_WAIT);
    log_console(WHO_CASHIER, ACTION__OPENED, LOCATION__CASHIER_QUEUE, REASON__NONE);
    sem_operation(MUSEUM_SEMID, SEM_MUSEUM_SHM, SEM_SIGNAL);

    while (CASH_OPEN) {
        if (msgrcv(CASH_MSQID, &MSQ_CASH, sizeof(MSQ_CASH.mvalue), MSQ_CASH_BUY, 0) == FAILURE) {
            if (errno == EINTR) continue;
            perror("kasjer-msgrcv-buy");
            exit(EXIT_FAILURE);
        }

        log_console(WHO__CASHIER, ACTION__RECIVED_PAY, LOCATION__CASH_QUEUE, REASON_NONE);

        MSQ_CASH.mtype = MSQ_CASH_BILL;
        if (msgsnd(CASH_MSQID, &MSQ_CASH, sizeof(MSQ_CASH.mvalue), 0) == FAILURE) {
            perror("kasjer-msgsnd-bill");
            exit(EXIT_FAILURE);
        }
    }

    log_console(WHO__CASHIER, ACTION_CLOSED, LOCATION__CASH_QUEUE, REASON__COMPLEX_CLOSED);
    return EXIT_SUCCESS;
}