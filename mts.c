/*
THOMAS PIETROVITO
V00973900
CSC 360
July 06 2025
*/

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <ctype.h>
#include <pthread.h>
#include <sys/time.h>

#define MAX 75

// timing struct
struct timeval start_time;

void init_timing(void) {
    gettimeofday(&start_time, NULL);
}

/* this function was inspired by code shared by Andre Noll on github and modified accoordingly. URL: https://github.com/ratschlab/dss/blob/master/tv.c */
void print_timestamp(void) {
    struct timeval now;
    gettimeofday(&now, NULL);

    // compute difference
    long  diff_sec  =  now.tv_sec  - start_time.tv_sec;
    long  diff_usec =  now.tv_usec - start_time.tv_usec;
    if (diff_usec < 0) {
        diff_sec  -= 1;
        diff_usec += 1000000;
    }

    // break into h/m/s and tenths
    int hours   = diff_sec / 3600;
    int mins    = (diff_sec % 3600) / 60;
    int secs    = diff_sec % 60;
    int tenths  = diff_usec / 100000;

    // format
    printf("%02d:%02d:%02d.%1d ", hours, mins, secs, tenths);
}

// init mutex and convar
pthread_mutex_t queue_mutex;
pthread_cond_t new_train_cond;
pthread_cond_t crossing_cond;
pthread_cond_t crossed_cond;

// init a struct for each train with all needed data
typedef struct train{

  int tid;
  int dir;
  int priority;
  
  int loading;
  int crossing;
  int total;
  
  int ready;
  int scheduled;
  int crossed;

  char temp[2];
  char *output;
  
} train;

// init linked lists to represent stations
typedef struct ready_list{
  train* train;
  struct ready_list* next;
} ready_list;

ready_list* east_head = NULL;
ready_list* west_head = NULL;

// helper function to add train node to linked list SIMULATES ADDING TRAIN TO A STATION
void add_train(ready_list** head, train* train){
  ready_list* new_node = malloc(sizeof(ready_list));
  new_node->train = train;
  new_node->next = NULL;
  
  if(*head == NULL){
    *head = new_node;
  }
  else {
    ready_list* cur = *head;
    while (cur->next != NULL){
      cur = cur->next;
    }
    cur->next = new_node;
  }
}

// scans the linked list and selects and removes the best train. best train is selected by priority, loading time, and then id.
train* best_train(ready_list** head){
  if (*head == NULL){
    return NULL;
  }

  ready_list* cur = *head;
  ready_list* best = cur;
  
  while (cur != NULL) {
    if ((cur->train->priority > best->train->priority) ||
	(cur->train->priority == best->train->priority && cur->train->loading < best->train->loading) ||
	(cur->train->priority == best->train->priority && cur->train->loading == best->train->loading &&
	 cur->train->tid < best->train->tid)){
      best = cur;
    }
    cur = cur->next;
  }
  
  // remove best from list
  if (best == *head) {
    *head = best->next;
  }

  else {
    ready_list* current = *head;
    while (current->next != best) {
      current = current->next;
    }
    current->next = best->next;
  }

  train* result = best->train;
  free(best);
  return result;
}

// decides which station the next train should come from
train* next_train(){
  
  train* next;
  
  // case 1: only east bound trains
  if (east_head != NULL && west_head == NULL){
    next = best_train(&east_head);
  }
        
  // case 2: only west bound trains
  else if(west_head != NULL && east_head == NULL){
    next = best_train(&west_head);
  }

  // case 3: both stations have trains queued
  else {

    train* east = east_head->train;
    train* west = west_head->train;
      
      
    if (east->priority > west->priority) {
      next = best_train(&east_head);
    }

    else if(west->priority > east->priority) {
      next = best_train(&west_head);
    }
      
    // if both trains have the same priority...
    else { 
      next = best_train(&west_head);
    }
  }
}

// train thread routine
void* train_routine(void* arg){
  train* cur = (train*)arg;
  
  // wait for train to load
  usleep(cur->loading * 100000);

  // set train to ready
  cur->ready = 1;
      
  print_timestamp();
  printf("Train %2d is ready to go %4s\n", cur->tid, cur->output);
      
  // first train loaded locks the mutex and gets in queue
  pthread_mutex_lock(&queue_mutex);

  // add the ready train to the correct queue
  if (cur->dir == 0){
    add_train(&east_head, cur);
  }
  else {
    add_train(&west_head, cur);
  }
  
  // sends ready signal
  pthread_cond_signal(&new_train_cond);

  // wait until scheduler gives signal to cross...
  while (cur->scheduled == 0){
    pthread_cond_wait(&crossing_cond, &queue_mutex);
  }

  // unlock mutex while crossing
  pthread_mutex_unlock(&queue_mutex);
  
  // print relative time and crossing messages
  print_timestamp();
  printf("Train %2d is ON the main track going %4s\n", cur->tid, cur->output);
  usleep(cur->crossing * 100000);
  
  // tell scheduler that train has crossed
  pthread_mutex_lock(&queue_mutex);
  cur->crossed = 1;
  pthread_cond_signal(&crossed_cond);
  pthread_mutex_unlock(&queue_mutex);
  print_timestamp();
  printf("Train %2d is OFF the main track after going %4s\n", cur->tid, cur->output);
  return NULL; 
  
}

// scheduler thread routine
void* scheduler_routine(void* arg){
  int train_count = *(int*)arg;
  int arrived = 0;
   
  pthread_mutex_lock(&queue_mutex);

  while (arrived < train_count){

    // base case: empty stations
    while(east_head == NULL && west_head == NULL){
      pthread_cond_wait(&new_train_cond, &queue_mutex);
    }

    //train* next = NULL;
    train* next = next_train();

    next->scheduled = 1;
    pthread_cond_broadcast(&crossing_cond);
    
    
    while(next->crossed != 1){
      pthread_cond_wait(&crossed_cond, &queue_mutex);
    }
    
    arrived ++;
  }
  
  pthread_mutex_unlock(&queue_mutex);
  return NULL;
}

// reads input and stores data in train strcuts
void read_input(char *data, train *train_list, int *train_count){

  FILE *file = fopen(data, "r");

  if (file == NULL){
    perror("Error opening schedule data file");
    exit(1);
  }

  else {

    while(fscanf(file, "%s %d %d",
		 train_list[*train_count].temp,
		 &train_list[*train_count].loading,
		 &train_list[*train_count].crossing) == 3){
      
      train_list[*train_count].tid = *train_count;
      train_list[*train_count].total = train_list[*train_count].loading + train_list[*train_count].crossing;

      train_list[*train_count].ready = 0;
      train_list[*train_count].scheduled = 0;
      train_list[*train_count].crossed =0;
      
      if(train_list[*train_count].temp[0] == 'e'){
	train_list[*train_count].dir = 0;
	train_list[*train_count].output = "East";
	train_list[*train_count].priority = 0;
      }
      
      if(train_list[*train_count].temp[0] == 'E'){
	train_list[*train_count].dir = 0;
	train_list[*train_count].output = "East";
	train_list[*train_count].priority = 1;
      }

     if(train_list[*train_count].temp[0] == 'w'){
	train_list[*train_count].dir = 1;
	train_list[*train_count].output = "West";
	train_list[*train_count].priority = 0;
      }

      
      if(train_list[*train_count].temp[0] == 'W'){
	train_list[*train_count].dir = 1;
	train_list[*train_count].output = "West";
	train_list[*train_count].priority = 1;
      }

      (*train_count) ++;
    }
  }
  fclose(file);
}

int main(int argc, char* argv[]){
  
  train train_list[MAX];
  int train_count = 0;

  // READ & EVALUATE
  if (argc < 2){
    perror("Error: missing filename argument\n");
    exit(1);
  }

  if(argc > 2){
    perror("Error: too many arguments\n");
    exit(1);
  }
  
  read_input(argv[1], train_list, &train_count);

  init_timing();

  // PROCESS
  pthread_mutex_init(&queue_mutex, NULL);
  pthread_cond_init(&new_train_cond, NULL);
  pthread_cond_init(&crossing_cond, NULL);
  pthread_cond_init(&crossed_cond, NULL);
  
  if(train_count == 0){
    perror("No trains to schedule.\n");
    return 1;
  }

  // init threads and convar
  pthread_t thread[train_count + 1];
  
  // create a thread for each train
  for(int i = 0; i < train_count; i++){
    if (pthread_create(&thread[i], NULL, &train_routine, &train_list[i]) != 0){
      perror("Failed to create train thread\n");
      return 1;
    }
  }

  // create extra thread for scheduler
  if (pthread_create(&thread[train_count], NULL, &scheduler_routine, &train_count) != 0){
    perror("Failed to create scheduler thread\n.");
    return 1;
  }
  
  // join all threads
  for(int i = 0; i < train_count + 1; i++){
    if(pthread_join(thread[i], NULL) != 0){
      perror("Error joining threads.\n");
      return 1;
    }
  }
  
  // fclose(file);
  pthread_mutex_destroy(&queue_mutex); 
  pthread_cond_destroy(&new_train_cond);
  pthread_cond_destroy(&crossing_cond);
  pthread_cond_destroy(&crossed_cond);
  
  return 0;


}

