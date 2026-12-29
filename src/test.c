#include "../libs/global.h"
#include "../libs/config.h"
#include "../libs/loggin.h"

#if defined(__linux__)
union semun {
    int val;
    struct semid_ds *buf;
    unsigned short *array;
    struct seminfo *__buf;
};
#endif

static int tests_passed = 0;
static int tests_failed = 0;

#define CHECK(cond, msg)                                                       \
    do {                                                                       \
        if (cond) {                                                            \
            printf("[PASS] %s\n", msg);                                        \
            tests_passed++;                                                    \
        } else {                                                               \
            fprintf(stderr, "[FAIL] %s (linia %d)\n", msg, __LINE__);          \
            tests_failed++;                                                    \
        }                                                                      \
    } while (0)

typedef struct {
    int cash_msqid;
    int sec_msqid;
    int semid;
    int shmid;
    MuseumData *shm_ptr;
} TestIpc;

static void cleanup_ipc_by_keys(void) {
    int id;
    if ((id = msgget(get_ipc_key(KEY_CASH_MSQ), 0600)) != -1) {
        msgctl(id, IPC_RMID, NULL);
    }
    if ((id = msgget(get_ipc_key(KEY_SECURITY_MSQ), 0600)) != -1) {
        msgctl(id, IPC_RMID, NULL);
    }
    if ((id = semget(get_ipc_key(KEY_MUSEUM_SEM), 0, 0600)) != -1) {
        semctl(id, 0, IPC_RMID);
    }
    if ((id = shmget(get_ipc_key(KEY_MUSEUM_SHM), 0, 0600)) != -1) {
        shmctl(id, IPC_RMID, NULL);
    }
}

static bool setup_test_ipc(TestIpc *ipc) {
    cleanup_ipc_by_keys();

    ipc->cash_msqid = msgget(get_ipc_key(KEY_CASH_MSQ), IPC_CREAT | IPC_EXCL | 0600);
    ipc->sec_msqid  = msgget(get_ipc_key(KEY_SECURITY_MSQ), IPC_CREAT | IPC_EXCL | 0600);
    ipc->semid      = semget(get_ipc_key(KEY_MUSEUM_SEM), SEM_MUSEUM_NUM, IPC_CREAT | IPC_EXCL | 0600);
    ipc->shmid      = shmget(get_ipc_key(KEY_MUSEUM_SHM), sizeof(MuseumData), IPC_CREAT | IPC_EXCL | 0600);

    if (ipc->cash_msqid == -1 || ipc->sec_msqid == -1 || ipc->semid == -1 || ipc->shmid == -1) {
        perror("setup_test_ipc");
        cleanup_ipc_by_keys();
        return false;
    }

    union semun arg;
    unsigned short vals[SEM_MUSEUM_NUM] = {1, SECURITY_MAX_PER_STATION, SECURITY_MAX_PER_STATION};
    arg.array = vals;
    if (semctl(ipc->semid, 0, SETALL, arg) == -1) {
        perror("semctl SETALL");
        cleanup_ipc_by_keys();
        return false;
    }

    ipc->shm_ptr = (MuseumData *)shmat(ipc->shmid, NULL, 0);
    if (ipc->shm_ptr == (void *)-1) {
        perror("shmat");
        cleanup_ipc_by_keys();
        return false;
    }
    memset(ipc->shm_ptr, 0, sizeof(MuseumData));
    ipc->shm_ptr->station_gender[0] = -1;
    ipc->shm_ptr->station_gender[1] = -1;
    return true;
}

static void teardown_test_ipc(TestIpc *ipc) {
    if (ipc->shm_ptr && ipc->shm_ptr != (void *)-1) {
        shmdt(ipc->shm_ptr);
        ipc->shm_ptr = NULL;
    }
    cleanup_ipc_by_keys();
}

/* ==================== 1. TEST CONFIG ==================== */
static void test_config(void) {
    printf("\n=== 1. Test modulu config (libs/config.h) ===\n");
    set_config_vars();
    check_config();

    CHECK(TIME_START == time_HHMM(9, 0), "TIME_START == 09:00");
    CHECK(TIME_END == time_HHMM(18, 0), "TIME_END == 18:00");
    CHECK(MUSEUM_OPEN_TIME == time_HHMM(9, 0), "MUSEUM_OPEN_TIME == 09:00");
    CHECK(MUSEUM_CLOSE_TIME == time_HHMM(18, 0), "MUSEUM_CLOSE_TIME == 18:00");
    CHECK(MUSEUM_NOCTURNE_CLOSE_TIME == time_HHMM(21, 0), "MUSEUM_NOCTURNE_CLOSE_TIME == 21:00");
    CHECK(MUSEUM_FREE_EVENING_CLOSE_TIME == time_HHMM(21, 45), "MUSEUM_FREE_EVENING_CLOSE_TIME == 21:45");
    CHECK(MUSEUM_EXIT_BEFORE_CLOSE_MIN == 30, "MUSEUM_EXIT_BEFORE_CLOSE_MIN == 30");
    CHECK(VISITOR_MIN_AGE == 10 && VISITOR_MAX_AGE == 100, "VISITOR age range 10..100");
    CHECK(CHILD_MIN_AGE == 1 && CHILD_MAX_AGE == 9, "CHILD age range 1..9 (<10)");
    CHECK(TICKET_PRICE_EEA_CFG == 22 && TICKET_PRICE_NON_EEA_CFG == 32, "Ceny biletow 22 / 32 PLN");
    CHECK(BAG_MAX_X == 55 && BAG_MAX_Y == 35 && BAG_MAX_Z == 20, "Limit bagazu 55x35x20 cm");
    CHECK(SECURITY_STATIONS_COUNT_CFG == 2 && SECURITY_MAX_PER_STATION_CFG == 3,
          "2 stanowiska kontroli po max 3 osoby");
    CHECK(SECURITY_MAX_QUEUE_SKIP_CFG == 5, "Max 5 przepuszczen w kolejce");
    CHECK(VISITOR_VIP_PERC == 10, "VISITOR_VIP_PERC == 10");
    CHECK(VISITOR_ONLINE_RES_PERC == 1, "Rezerwacje online ok. 1%");
}

/* ==================== 2. TEST HARMONOGRAMU I BILETOW ==================== */
static void test_schedule_and_tickets(void) {
    printf("\n=== 2. Test harmonogramu i zasad biletow ===\n");
    CHECK(!is_museum_open_day(4, 7, 2), "Wtorek zamkniety");
    CHECK(!is_museum_open_day(1, 1, 4), "1 stycznia zamkniety");
    CHECK(!is_museum_open_day(5, 1, 5), "1 maja zamkniety");
    CHECK(!is_museum_open_day(12, 25, 5), "25 grudnia zamkniety");
    CHECK(is_museum_open_day(4, 6, 1), "Poniedzialek otwarty");

    CHECK(museum_close_time_for_day(4, 6, 1, 18 * 60, 21 * 60, 21 * 60 + 45) == 18 * 60,
          "Poniedzialek zamkniecie o 18:00");
    CHECK(museum_close_time_for_day(4, 8, 3, 18 * 60, 21 * 60, 21 * 60 + 45) == 21 * 60,
          "Sroda nokturn do 21:00");
    CHECK(museum_close_time_for_day(4, 3, 5, 18 * 60, 21 * 60, 21 * 60 + 45) == 21 * 60 + 45,
          "Pierwszy piatek kwietnia: darmowy wieczor do 21:45");
    CHECK(museum_close_time_for_day(7, 3, 5, 18 * 60, 21 * 60, 21 * 60 + 45) == 21 * 60,
          "Pierwszy piatek lipca: bez darmowego wieczoru");

    CHECK(is_free_evening_slot(4, 3, 5, 19 * 60), "Pierwszy piatek kwietnia 19:00 = darmowy wieczor");
    CHECK(!is_free_evening_slot(8, 7, 5, 19 * 60), "Sierpien wykluczony z darmowych wieczorow");

    CHECK(!is_entry_allowed_at_time(4, 7, 2, 12 * 60, 9 * 60, 18 * 60, 21 * 60, 21 * 60 + 45, 30),
          "Wtorek 12:00: wejscie zabronione (dzien zamkniety)");
    CHECK(!is_entry_allowed_at_time(1, 1, 4, 12 * 60, 9 * 60, 18 * 60, 21 * 60, 21 * 60 + 45, 30),
          "1 stycznia 12:00: wejscie zabronione (swieto)");
    CHECK(!is_entry_allowed_at_time(4, 6, 1, 8 * 60 + 59, 9 * 60, 18 * 60, 21 * 60, 21 * 60 + 45, 30),
          "Poniedzialek 08:59: przed otwarciem");
    CHECK(is_entry_allowed_at_time(4, 6, 1, 17 * 60 + 29, 9 * 60, 18 * 60, 21 * 60, 21 * 60 + 45, 30),
          "Poniedzialek 17:29: ostatnie wejscie dozwolone");
    CHECK(!is_entry_allowed_at_time(4, 6, 1, 17 * 60 + 30, 9 * 60, 18 * 60, 21 * 60, 21 * 60 + 45, 30),
          "Poniedzialek 17:30: wyjscie 30 min przed zamknieciem");
    CHECK(is_entry_allowed_at_time(4, 8, 3, 20 * 60 + 29, 9 * 60, 18 * 60, 21 * 60, 21 * 60 + 45, 30),
          "Sroda nokturn 20:29: wejscie dozwolone");
    CHECK(!is_entry_allowed_at_time(4, 8, 3, 20 * 60 + 30, 9 * 60, 18 * 60, 21 * 60, 21 * 60 + 45, 30),
          "Sroda nokturn 20:30: wyjscie 30 min przed zamknieciem");
    CHECK(is_entry_allowed_at_time(4, 3, 5, 21 * 60 + 14, 9 * 60, 18 * 60, 21 * 60, 21 * 60 + 45, 30),
          "Pierwszy piatek kwietnia 21:14: ostatnie wejscie darmowego wieczoru");
    CHECK(!is_entry_allowed_at_time(4, 3, 5, 21 * 60 + 15, 9 * 60, 18 * 60, 21 * 60, 21 * 60 + 45, 30),
          "Pierwszy piatek kwietnia 21:15: 30 min przed zamknieciem");

    CHECK(is_eligible_for_free_ticket(17, false, false), "Mlodziez < 18 = darmowy bilet");
    CHECK(is_eligible_for_free_ticket(25, true, false), "Mlodziez < 26 EOG = darmowy bilet");
    CHECK(!is_eligible_for_free_ticket(25, false, false), "Mlodziez < 26 spoza EOG = platny bilet");
    CHECK(!is_eligible_for_free_ticket(30, true, false), "Dorosly 30 EOG = platny bilet");
    CHECK(is_eligible_for_free_ticket(30, false, true), "Darmowy wieczor = darmowy bilet");
}

/* ==================== 3. TESTY INTEGRACYJNE CASHIER + SECURITY ==================== */
static void send_cash_and_wait(int cash_msqid, CashMsq *req, CashMsq *resp) {
    req->visitor_pid = getpid();
    CHECK(msgsnd(cash_msqid, req, sizeof(CashMsq) - sizeof(long), 0) == 0,
          "msgsnd do kasy");
    ssize_t r = msgrcv(cash_msqid, resp, sizeof(CashMsq) - sizeof(long), pid_to_mtype(getpid()), 0);
    CHECK(r == (ssize_t)(sizeof(CashMsq) - sizeof(long)), "msgrcv odpowiedzi z kasy");
}

static void send_sec_and_wait(int sec_msqid, SecurityMsq *req, SecurityMsq *resp) {
    req->mtype = MSQ_SECURITY_CHECK;
    req->visitor_pid = getpid();
    CHECK(msgsnd(sec_msqid, req, sizeof(SecurityMsq) - sizeof(long), 0) == 0,
          "msgsnd do ochrony");
    ssize_t r = msgrcv(sec_msqid, resp, sizeof(SecurityMsq) - sizeof(long), pid_to_mtype(getpid()), 0);
    CHECK(r == (ssize_t)(sizeof(SecurityMsq) - sizeof(long)), "msgrcv odpowiedzi z ochrony");
}

static void test_integration(void) {
    printf("\n=== 3. Test integracyjny: cashier.c, security.c, visitor.c ===\n");

    int rc_cash = system("gcc -Wall -Wextra -Ilibs src/cashier.c -o /tmp/test_museum_cashier -lpthread");
    int rc_sec  = system("gcc -Wall -Wextra -Ilibs src/security.c -o /tmp/test_museum_security -lpthread");
    int rc_vis  = system("gcc -Wall -Wextra -Ilibs src/visitor.c -o /tmp/test_museum_visitor -lpthread");

    CHECK(rc_cash == 0, "Kompilacja src/cashier.c bez bledow");
    CHECK(rc_sec == 0, "Kompilacja src/security.c bez bledow");
    CHECK(rc_vis == 0, "Kompilacja src/visitor.c bez bledow");
    if (rc_cash != 0 || rc_sec != 0 || rc_vis != 0) {
        return;
    }

    TestIpc ipc = {0};
    if (!setup_test_ipc(&ipc)) {
        CHECK(false, "Utworzenie IPC dla testu integracyjnego");
        return;
    }

    pid_t cashier_pid = fork();
    if (cashier_pid == 0) {
        execl("/tmp/test_museum_cashier", "cashier", (char *)NULL);
        _exit(10);
    }

    pid_t sec_pid = fork();
    if (sec_pid == 0) {
        execl("/tmp/test_museum_security", "security", (char *)NULL);
        _exit(11);
    }

    usleep(100000);

    // 1) Bilet standardowy EOG -> 22 PLN
    CashMsq req, resp;
    memset(&req, 0, sizeof(req));
    req.mtype = MSQ_CASH_BUY;
    req.age = 35;
    req.is_eea = true;
    send_cash_and_wait(ipc.cash_msqid, &req, &resp);
    CHECK(resp.status == MSQ_CASH_TICKET && resp.price == 22,
          "Kasjer sprzedaje bilet EOG za 22 PLN");

    // 2) Bilet standardowy spoza EOG -> 32 PLN
    memset(&req, 0, sizeof(req));
    req.mtype = MSQ_CASH_BUY;
    req.age = 24;
    req.is_eea = false;
    send_cash_and_wait(ipc.cash_msqid, &req, &resp);
    CHECK(resp.status == MSQ_CASH_TICKET && resp.price == 32,
          "Kasjer sprzedaje bilet spoza EOG (<26) za 32 PLN");

    // 3) Darmowy bilet <26 EOG bez rezerwacji online -> odrzucony
    memset(&req, 0, sizeof(req));
    req.mtype = MSQ_CASH_RESERVE;
    req.age = 22;
    req.is_eea = true;
    req.is_online_reservation = false;
    send_cash_and_wait(ipc.cash_msqid, &req, &resp);
    CHECK(resp.status == MSQ_CASH_NO_RESERVATION,
          "Brak rezerwacji online dla darmowego biletu -> odrzucenie");

    // 4) Darmowy bilet <18 z rezerwacja online -> 0 PLN
    memset(&req, 0, sizeof(req));
    req.mtype = MSQ_CASH_RESERVE;
    req.age = 15;
    req.is_eea = false;
    req.is_online_reservation = true;
    send_cash_and_wait(ipc.cash_msqid, &req, &resp);
    CHECK(resp.status == MSQ_CASH_TICKET && resp.price == 0,
          "Darmowy bilet <18 z rezerwacja online -> wydany za 0 PLN");

    // 5) Kontrola bezpieczenstwa: bagaz 55x35x20 -> PASS
    SecurityMsq sreq, sresp;
    memset(&sreq, 0, sizeof(sreq));
    sreq.age = 35;
    sreq.is_male = true;
    sreq.has_ticket = true;
    sreq.bag_x = 55;
    sreq.bag_y = 35;
    sreq.bag_z = 20;
    send_sec_and_wait(ipc.sec_msqid, &sreq, &sresp);
    CHECK(sresp.status == MSQ_SECURITY_PASS, "Ochrona przepuszcza bagaz 55x35x20 cm");

    // 6) Kontrola bezpieczenstwa: za duzy bagaz -> REJECT_BAG -> zwrot biletu OK
    memset(&sreq, 0, sizeof(sreq));
    sreq.age = 35;
    sreq.is_male = false;
    sreq.has_ticket = true;
    sreq.bag_x = 56;
    sreq.bag_y = 35;
    sreq.bag_z = 20;
    send_sec_and_wait(ipc.sec_msqid, &sreq, &sresp);
    CHECK(sresp.status == MSQ_SECURITY_REJECT_BAG, "Ochrona odrzuca bagaz 56x35x20 cm");

    memset(&req, 0, sizeof(req));
    req.mtype = MSQ_CASH_REFUND;
    req.price = 22;
    req.status = MSQ_SECURITY_REJECT_BAG;
    send_cash_and_wait(ipc.cash_msqid, &req, &resp);
    CHECK(resp.status == MSQ_CASH_REFUND_OK, "Zwrot za platny bilet z powodu bagazu -> OK");

    // 7) Kontrola bezpieczenstwa: przedmiot niebezpieczny -> REJECT_DANGER -> zwrot ODMOWIONY
    memset(&sreq, 0, sizeof(sreq));
    sreq.age = 30;
    sreq.is_male = true;
    sreq.has_ticket = true;
    sreq.has_dangerous_item = true;
    sreq.bag_x = 20;
    sreq.bag_y = 20;
    sreq.bag_z = 10;
    send_sec_and_wait(ipc.sec_msqid, &sreq, &sresp);
    CHECK(sresp.status == MSQ_SECURITY_REJECT_DANGER, "Ochrona odrzuca przedmiot niebezpieczny");

    memset(&req, 0, sizeof(req));
    req.mtype = MSQ_CASH_REFUND;
    req.price = 32;
    req.status = MSQ_SECURITY_REJECT_DANGER;
    send_cash_and_wait(ipc.cash_msqid, &req, &resp);
    CHECK(resp.status == MSQ_CASH_REFUND_DENIED, "Brak zwrotu za przedmiot niebezpieczny");

    // 8) Sygnal wstrzymania (SIG_PAUSE_ENTRY) i wznowienia (SIG_RESUME_ENTRY)
    kill(sec_pid, SIG_PAUSE_ENTRY);
    usleep(50000);
    CHECK(ipc.shm_ptr->is_entry_blocked == true, "SIG_PAUSE_ENTRY ustawia is_entry_blocked = true");

    kill(sec_pid, SIG_RESUME_ENTRY);
    usleep(50000);
    CHECK(ipc.shm_ptr->is_entry_blocked == false, "SIG_RESUME_ENTRY ustawia is_entry_blocked = false");

    // 9) Test limitu pojemnosci z dzieckiem (dorosly + dziecko = 2 osoby)
    ipc.shm_ptr->visitors_count = 49;
    memset(&sreq, 0, sizeof(sreq));
    sreq.age = 35;
    sreq.is_male = true;
    sreq.has_child = true;
    sreq.has_ticket = true;
    sreq.bag_x = 20;
    sreq.bag_y = 20;
    sreq.bag_z = 10;
    send_sec_and_wait(ipc.sec_msqid, &sreq, &sresp);
    CHECK(sresp.status == MSQ_SECURITY_REJECT_FULL,
          "Dorosly + dziecko (2 os.) odrzucony gdy wolne tylko 1 miejsce (49/50)");
    ipc.shm_ptr->visitors_count = 0;

    // 10) Weryfikacja statystyk w SHM
    CHECK(ipc.shm_ptr->tickets_sold_today == 1 &&
          ipc.shm_ptr->tickets_reserved_today == 1 &&
          ipc.shm_ptr->returned_tickets == 1 &&
          ipc.shm_ptr->revenue_pln == 32,
          "Statystyki SHM zgodne (sprzedane=1, rezerwacje=1, zwroty=1, przychod=32 PLN)");
    CHECK(ipc.shm_ptr->entered_count == 1 && ipc.shm_ptr->rejected_count == 4,
          "Liczniki ochrony zgodne (weszlo=1, odrzucono=4: bagaz + niebezpieczny + para przy 49/50)");

    // 10) Uruchomienie prawdziwego procesu visitor.c
    pid_t vis_pid = fork();
    if (vis_pid == 0) {
        execl("/tmp/test_museum_visitor", "visitor", (char *)NULL);
        _exit(12);
    }
    int vis_st = 0;
    waitpid(vis_pid, &vis_st, 0);
    CHECK(WIFEXITED(vis_st) && WEXITSTATUS(vis_st) == EXIT_SUCCESS,
          "Proces src/visitor.c zakonczyl wizyte poprawnie");

    // Zamkniecie kasy i ochrony przez SIG_EVACUATE
    kill(cashier_pid, SIG_EVACUATE);
    kill(sec_pid, SIG_EVACUATE);

    int st_cash = 0, st_sec = 0;
    waitpid(cashier_pid, &st_cash, 0);
    waitpid(sec_pid, &st_sec, 0);
    CHECK(WIFEXITED(st_cash) && WEXITSTATUS(st_cash) == EXIT_SUCCESS,
          "Proces src/cashier.c zakonczyl prace po SIG_EVACUATE");
    CHECK(WIFEXITED(st_sec) && WEXITSTATUS(st_sec) == EXIT_SUCCESS,
          "Proces src/security.c zakonczyl prace po SIG_EVACUATE");

    teardown_test_ipc(&ipc);
    remove("/tmp/test_museum_cashier");
    remove("/tmp/test_museum_security");
    remove("/tmp/test_museum_visitor");
}

static void test_director_loop(void) {
    printf("\n=== 4. Test procesu director.c (pelna petla 2 dni: pon otwarty + wt zamkniety) ===\n");
    int rc_dir = system("gcc -Wall -Wextra -Ilibs src/director.c -o /tmp/test_museum_director -lpthread");
    CHECK(rc_dir == 0, "Kompilacja src/director.c bez bledow");
    if (rc_dir != 0) return;

    int rc_b = system("mkdir -p build && gcc -Wall -Wextra -Ilibs src/cashier.c -o build/cashier -lpthread && gcc -Wall -Wextra -Ilibs src/security.c -o build/security -lpthread && gcc -Wall -Wextra -Ilibs src/visitor.c -o build/visitor -lpthread");
    CHECK(rc_b == 0, "Kompilacja build/{cashier,security,visitor}");
    if (rc_b != 0) {
        remove("/tmp/test_museum_director");
        return;
    }

    int rc_bad = system("/tmp/test_museum_director -5 >/dev/null 2>&1");
    CHECK(rc_bad != 0, "director odrzuca niepoprawna liczbe dni (-5)");

    // Pelna petla 2 dni symulacji (dzien 1: otwarte, dzien 2: wtorek zamkniety)
    pid_t dpid = fork();
    if (dpid == 0) {
        execl("/tmp/test_museum_director", "director", "2", (char *)NULL);
        _exit(20);
    }
    int st = 0;
    waitpid(dpid, &st, 0);
    CHECK(WIFEXITED(st) && WEXITSTATUS(st) == EXIT_SUCCESS,
          "director zakonczyl petle 2 dni poprawnie (EXIT_SUCCESS)");

    CHECK(msgget(get_ipc_key(KEY_CASH_MSQ), 0600) == -1 && errno == ENOENT,
          "director usunal kolejke kasy (IPC_RMID)");
    CHECK(msgget(get_ipc_key(KEY_SECURITY_MSQ), 0600) == -1 && errno == ENOENT,
          "director usunal kolejke ochrony (IPC_RMID)");
    CHECK(semget(get_ipc_key(KEY_MUSEUM_SEM), 0, 0600) == -1 && errno == ENOENT,
          "director usunal semafory (IPC_RMID)");
    CHECK(shmget(get_ipc_key(KEY_MUSEUM_SHM), 0, 0600) == -1 && errno == ENOENT,
          "director usunal pamiec dzielona (IPC_RMID)");

    remove("/tmp/test_museum_director");
    system("rm -rf build");
}

int main(void) {
    test_config();
    test_schedule_and_tickets();
    test_integration();
    test_director_loop();

    printf("\n=== Podsumowanie ===\n");
    printf("Zaliczone: %d, Niezaliczone: %d\n", tests_passed, tests_failed);
    return tests_failed == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
