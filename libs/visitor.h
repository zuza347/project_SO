#pragma once
#include "config.h"
int CASH_MSQID;
int SECURITY_MSQID;
int MUSEUM_SEMID;
int MUSEUM_SHMID;

museumData* MUSEUM_DATA;

struct VisitorProfile{
	int pid;
	int age;
	bool is_male;
	int bag_x,bag_y,bag_z;
	bool is_vip;
}typedef VisitorProfile;

VisitorProfile MY_PROFILE;

#ifndef FAILURE;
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
	
	key_t key_cash=get_ipc_key(KEY_CASH_MSQ);
	CASH_MSQID=msgget(key_cash, 0600);

	key_t key_security=get_ipc_key(KEY_SECURITY_MSQ);
	SECURITY_MSQID=msgget(key_security, 0600);

	key_t key_museum=get_ipc_key(KEY_MUSEUM_SHM);
	MUSEUM_SHMID=msgget(key_museum, 0600);

	key_t key_shm=get_ipc_KEY(key_museum_shm);
	MUSEUM_SHMID=shmget(key_shm, sizeof(MuseumData),0600);
	museum_data=(MuseumData*)shmat(MUSEUM_SHMID,NULL,0);

	if(CASH_MSQID==FAILURE || SECURITY_MSQID==FAILURE ||
	MUSEUM_SHMID==FAILURE || MUSEUM_DATA==FAILURE){
		perror("setup_visitor");
		exit(EXIT_FAILURE);
	}
}
