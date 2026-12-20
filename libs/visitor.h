#pragma once
#include "config.h"
int CASH_MSQID;
int SECURITY_MSQID;
int MUSEUM_SEMID;
int MUSEUM_SHMID;

MuseumData* MUSEUM_DATA;

struct VisitorProfile{
	int pid;
	int age;
	bool is_male;
	int bag_x,bag_y,bag_z;
	bool is_vip;
	
}typedef VisitorProfile;

VisitorProfile MY_PROFILE;

#ifndef FAILURE
#define FAILURE -1
#endif

void generate_profile(){
	MY_PROFILE.pid=getpid();
	MY_PROFILE.age=(rand()%60)+7;
	MY_PROFILE.is_male=(rand()%2);
	MY_PROFILE.bag_x=(rand()%70)+10;
	MY_PROFILE.bag_y=(rand()%70)+10;
	MY_PROFILE.bag_z=(rand()%70)+10;
	MY_PROFILE.is_vip=(rand()%2);
}
void setup_visitor(){
	srand(time(NULL)^getpid());
	generate_profile();
	
	//kolejka kasy
	key_t key_cash=get_ipc_key(KEY_CASH_MSQ);
	CASH_MSQID=msgget(key_cash, 0600);

	//kolejka ochrony
	key_t key_security=get_ipc_key(KEY_SECURITY_MSQ);
	SECURITY_MSQID=msgget(key_security, 0600);

	//semafory museum
	key_t key_msem=get_ipc_key(KEY_MUSEUM_SEM);
	MUSEUM_SEMID=semget(key_msem, SEM_MUSEUM_EUM, 0600);

	//pamiec dzielona muzeum
	key_t key_shm=get_ipc_key(KEY_MUSEUM_SHM);
	MUSEUM_SHMID=shmget(key_shm, sizeof(MuseumData),0600);
	MUSEUM_DATA=(MuseumData*)shmat(MUSEUM_SHMID,NULL,0);

	if (CASH_MSQID == FAILURE || SECURITY_MSQID == FAILURE ||
		 MUSEUM_SEMID == FAILURE || MUSEUM_SHMID == FAILURE ||
		 MUSEUM_DATA == (void*)-1) { 
			perror("setup_visitor"); exit(EXIT_FAILURE); 
		}
}

static inline void run_visitor_cash(){
	if(!MY_PROFILE.is_vip){
		MSQ_CASH.mtype=MSQ_CASH_BUY;
		MSQ_CASH.mvalue=MY_PROFILE.pid;

		//wysylanie wiadomosci do kasy
		if(msgsnd(CASH_MSQID,&MSQ_CASH,sizeof(MSQ_CASH.mvalue),0)==FAILURE){
			perror("client-msgssnd-buy");
			exit(EXIT_FAILURE);
		}
		log_console(WHO__VISITOR, ACTION__ENTERED, LOCATION__MUSEUM, REASON__NONE);
		if(msgrcv(CASH_MSQID,&MSQ_CASH,sizeof(MSQ_CASH.mvalue),MSQ_CASH_BILL,0)==FAILURE){
			perror("client-msgrcv-bill");
			exit(EXIT_FAILURE);
		}
		log_console(WHO__VISITOR,ACTION__RECIVED_BILL,LOCATION__CASH_QUEUE,REASON__NONE);
	}
}
static inline void run_visitor_security(){
	sem_operation(MUSEUM_SEMID,SEM_SECURITY_STATION_1,SEM_WAIT);

	MSQ_SECURITY.mtype=MSQ_SECURITY_CHECK;
	MSQ_SECURITY.visitor_pid=MY_PROFILE.pid;
	MSQ_SECURITY.age=MY_PROFILE.age;
	MSQ_SECURITY.is_male=MY_PROFILE.is_male;
	MSQ_SECURITY.bag_x=MY_PROFILE.bag_x;
	MSQ_SECURITY.bag_y=MY_PROFILE.bag_y;
	MSQ_SECURITY.bag_z=MY_PROFILE.bag_z;
	MSQ_SECURITY.is_vip=MY_PROFILE.is_vip;


	if(msgsnd(SECURITY_MSQID, &MSQ_SECURITY, sizeof(SecurityMsq) - sizeof(long), 0) == FAILURE){
		perror("visitor-msgsnd-security");
		sem_operation(MUSEUM_SEMID, SEM_SECURITY_STATION_1, SEM_SIGNAL);
		exit(EXIT_FAILURE);
	}
	if(msgrcv(SECURITY_MSQID,&MSQ_SECURITY, sizeof(SecurityMsq)-sizeof(long),MY_PROFILE.pid,0)==FAILURE){
		perror("client-msgrcv-security");
		sem_operation(MUSEUM_SEMID,SEM_SECURITY_STATION_1,SEM_SIGNAL);
		exit(EXIT_FAILURE);
	}
	sem_operation(MUSEUM_SEMID,SEM_SECURITY_STATION_1,SEM_SIGNAL);

	if(MSQ_SECURITY.status==MSQ_SECURITY_REJECT){
		log_console(WHO__VISITORS,ACTION__LEFT,LOCATION__CASH_QUEUE,REASON__NOT_ENOUGH_SPACE);
		shmdt(MUSEUM_DATA);
		exit(EXIT_SUCCESS);
	}
}
static inline void run_visitor_in(){
	sem_operation(MUSEUM_SEMID,SEM_MUSEUM_SHM,SEM_WAIT);
	if(MUSEUM_DATA->is_entry_blocked || MUSEUM_DATA->visitors_count >= COMPLEX_MAX_CAPACITY){
		log_console(WHO__VISITORS, ACTION__LEFT, LOCATION__MUSEUM_COMPLEX, REASON__NOT_ENOUGH_SPACE)
		sem_operation(MUSEUM_SEMID,SEM_MUSEUM_SHM,SEM_SIGNAL);
		shmdt(MUSEUM_DATA);
		exit(EXIT_SUCCESS);
	}
	MUSEUM_DATA->pid_visitors[MUSEUM_DATA->visitors_count]=MY_PROFILE.pid;
	MUSEUM_DATA->visitors_count++;
	log_console(WHO__VISITORS, ACTION__ENTERED, LOCATION__MUSEUM_COMPLEX, REASON__NONE);

	sem_operation(MUSEUM_SEMID,SEM_MUSEUM_SHM,SEM_SIGNAL);

	sleep(rand()%4+1);
	sem_operation(MUSEUM_SEMID,SEM_MUSEUM_SHM,SEM_WAIT);
	MUSEUM_DATA->visitors_count--;
	log_console(WHO__VISITOR,ACTION__LEFT,LOCATION__MUSEUM_COMPLEX, REASON__NONE);
	sem_operation(MUSEUM_SEMID,SEM_MUSEUM_SHM,SEM_SIGNAL);
	shmdt(MUSEUM_DATA);
}
