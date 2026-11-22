#include "structures.h"

#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <limits.h>

static char *copy_string(const char *source)
{
    char *copy = malloc(strlen(source) + 1);
    if (copy != NULL) {
        strcpy(copy, source);
    }
    return copy;
}

static void free_user(person_t *user)
{
    free(user->name);
    free(user->surname);
    free(user->father_name);
    free(user->operations);
    free(user);
}

int creat_user(users_t *users, int id,
               const char *name, const char *surname,
               const char *father_name, int count)
{
    if (count < 0 || (size_t)count > (size_t)-1 / sizeof(operation)) {
        return 1;
    }

    person_t *person = calloc(1, sizeof(*person));
    if (person == NULL) {
        return 1;
    }

    person->id = id;
    person->name = copy_string(name);
    person->surname = copy_string(surname);
    person->father_name = copy_string(father_name);
    person->capacity = count;
    if (count > 0) {
        person->operations = malloc(sizeof(operation) * (size_t)count);
    }
    if (person->name == NULL || person->surname == NULL ||
        person->father_name == NULL ||
        (count > 0 && person->operations == NULL)) {
        free_user(person);
        return 1;
    }

    if (users->length == users->capacity) {
        if (users->capacity > INT_MAX / 2) {
            free_user(person);
            return 1;
        }
        int new_capacity = users->capacity == 0 ? 1 : users->capacity * 2;
        if ((size_t)new_capacity > (size_t)-1 / sizeof(*users->users)) {
            free_user(person);
            return 1;
        }
        person_t **new_users = realloc(users->users,(size_t)new_capacity * sizeof(*new_users));
        if (new_users == NULL) {
            free_user(person);
            return 1;
        }
        users->users = new_users;
        users->capacity = new_capacity;
    }

    users->users[users->length] = person;
    users->length++;
    return 0;
}

int add_operation(person_t *user, int day, int month, int year,
                  int hour, int minute, int second,
                  category status, float summa)
{
    if (user->count >= user->capacity) {
        return 1;
    }
    operation *op = &user->operations[user->count];
    op->day = day;
    op->month = month;
    op->year = year;
    op->hour = hour;
    op->minute = minute;
    op->second = second;
    op->status = status;
    op->summa = (int)lroundf(summa * 100.0f); /* to avoid measurement error */
    user->count++;
    return 0;
}

void free_users(users_t *users)
{
    for (int i = 0; i < users->length; i++) {
        free_user(users->users[i]);
    }
    free(users->users);
    users->users = NULL;
    users->length = 0;
    users->capacity = 0;
}

int tracking_outflows(person_t **users, int length, track *users_tracking,
                      int start_day, int start_month, int start_year,
                      int end_day, int end_month, int end_year)
{
    int start_date = start_year * 10000 + start_month * 100 + start_day;
    int end_date = end_year * 10000 + end_month * 100 + end_day;
    for (int i = 0; i < length; i++) {
        person_t *user = users[i];
        users_tracking[i].id = user->id;
        for (int j = 0; j < user->count; j++) {
            operation *op = &user->operations[j];
            int date = op->year * 10000 + op->month * 100 + op->day;
            if (op->status == outflow &&
                date >= start_date && date <= end_date) {
                users_tracking[i].summa += op->summa;
                }
        }
    }
    return 0;
}
