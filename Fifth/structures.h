#ifndef FIFTH_STRUCTURES_H
#define FIFTH_STRUCTURES_H

typedef enum {
    inflow,
    outflow
} category;

typedef struct operation {
    int day;
    int month;
    int year;
    int hour;
    int minute;
    int second;
    category status;
    int summa;
} operation;

typedef struct {
    int id;
    char *name;
    char *surname;
    char *father_name;
    int count;
    int capacity;
    operation *operations;
} person_t;

typedef struct {
    person_t **users;
    int length;
    int capacity;
} users_t;

typedef struct {
    int id;
    double summa;
} track;

int creat_user(users_t *users, int id,
               const char *name, const char *surname,
               const char *father_name, int count);
int add_operation(person_t *user, int day, int month, int year,
                  int hour, int minute, int second,
                  category status, float summa);
void free_users(users_t *users);
int tracking_outflows(person_t **users, int length, track *users_tracking,
                      int start_day, int start_month, int start_year,
                      int end_day, int end_month, int end_year);

#endif
