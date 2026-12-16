#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include "visitor.h"
#include "cashier.h"

int main(){
    
    setup_visitor();

    log_console(WHO__VISITOR, ACTION__ENTERED, LOCATION__MUSEUM, REASON__NONE);

    //wysylanie wiadomosci do kasy
    MSQ_CASH.mtype=MSQ_CASH_BUY;
    MSQ_CASH.mvalue=MY_PROFILE.pid;
    if (msgsnd(CASH_MSQID,&MSQ_CASH,sizeof(MSQ_CASH.mvalue),0)==FAILURE){
        perror("visitor-msgsnd-buy");
        exit(EXIT_FAILURE);
    }

    //czekanie na rachunek
    if (msgrcv(CASH_MSQID,&MSQ_CASH,sizeof(MSQ_CASH.mvalue),MSQ_CASH_BILL,0)==FAILURE){
        perror("visitor-msgrcv-bill");
        exit(EXIT_FAILURE);
    }

    log_console(WHO__VISITOR,ACTION__RECIVED_BILL,LOCATION__CASH_QUEUE,REASON_NONE);

    //wysylanie wiadomosci do ochrony
    MSQ_SECURITY.mtype=MSQ_SECURITY_CHECK;
    MSQ_SECURITY.mvalue=MY_PROFILE.pid;
    if (msgsnd(SECURITY_MSQID,&MSQ_SECURITY,sizeof(MSQ_SECURITY.mvalue),0)==FAILURE){
        perror("visitor-msgsnd-check");
        exit(EXIT_FAILURE);
    }

    log_console(WHO__VISITOR,ACTION__SENT_TO_CHECK,LOCATION__SECURITY_QUEUE,REASON_NONE);

    return EXIT_SUCCESS;
}
