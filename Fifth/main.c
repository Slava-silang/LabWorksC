//
// Created by slava on 21.11.2026.
//
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "structures.h"
#define data_format_len 8

static int read_line(FILE *file, char *line, int size)
{
    if (fgets(line, size, file) == NULL) {
        return ferror(file) ? -1 : 0;
    }
    if (strchr(line, '\n') == NULL && !feof(file)) {
        int ch = fgetc(file);
        if (ch != EOF || ferror(file)) {
            return -1;
        }
    }
    line[strcspn(line, "\r\n")] = '\0';
    return 1;
}

static int read_users(FILE *file, users_t *users)
{
    char line[1024];
    int result;

    while ((result = read_line(file, line, sizeof(line))) == 1) {
        int id, count;
        char extra;
        char surname[128], name[128], father_name[128];

        if (sscanf(line, "%d %c", &id, &extra) != 1) {
            return 1;
        }
        if (read_line(file, line, sizeof(line)) != 1 ||
            sscanf(line, "%127[^\t]\t%127[^\t]\t%127[^\t]%c",
                   surname, name, father_name, &extra) != 3) {
            return 1;
        }
        if (read_line(file, line, sizeof(line)) != 1 ||
            sscanf(line, "%d %c", &count, &extra) != 1 || count < 0) {
            return 1;
        }

        if (creat_user(users, id, name, surname, father_name, count)) {
            return 1;
        }
        person_t *user = users->users[users->length - 1];

        for (int i = 0; i < count; i++) {
            int day, month, year, hour, minute, second;
            char status[32];
            float summa;
            category type;

            if (read_line(file, line, sizeof(line)) != 1 ||
                sscanf(line, "%d.%d.%d %d.%d.%d %31s %f %c",
                       &day, &month, &year, &hour, &minute, &second,
                       status, &summa, &extra) != 8) {
                return 1;
            }
            if (strcmp(status, "Приход") == 0) {
                type = inflow;
            } else if (strcmp(status, "Расход") == 0) {
                type = outflow;
            } else {
                return 1;
            }
            if (day < 1 || day > 31 || month < 1 || month > 12 ||
                year < 0 || year > 99 || hour < 0 || hour > 23 ||
                minute < 0 || minute > 59 || second < 0 || second > 59 ||
                !isfinite(summa) || summa <= 0) {
                return 1;
            }
            if (add_operation(user, day, month, year, hour, minute, second,
                              type, summa)) {
                return 1;
            }
        }
    }
    return result == -1;
}

int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Invalid number of arguments\n");
        return 1;
    }
    char *path = argv[1];
    char start[data_format_len + 1] = {0}, end[data_format_len + 1] = {0};
    printf("Data format: DD.MM.YY\n");
    printf("Enter start: ");
    if (scanf("%8s", start) != 1) {
        return 1;
    }
    printf("Enter end: ");
    if (scanf("%8s", end) != 1) {
        return 1;
    }
    start[data_format_len] = '\0';
    end[data_format_len] = '\0';
    int start_day, start_month, start_year,
    end_day, end_month, end_year;
    if (sscanf(start, "%d.%d.%d", &start_day, &start_month, &start_year) != 3) {
        fprintf(stderr, "Invalid start date\n");
        return 1;
    }
    if (sscanf(end, "%d.%d.%d", &end_day, &end_month, &end_year) != 3) {
        fprintf(stderr, "Invalid end date\n");
        return 1;
    }
    users_t users_information = {0};
    FILE *f = fopen(path, "r");
    if (f == NULL) {
        fprintf(stderr, "Unable to open file\n");
        return 1;
    }

    if (read_users(f, &users_information)) {
        fprintf(stderr, "Invalid client data or memory allocation error\n");
        fclose(f);
        free_users(&users_information);
        return 1;
    }
    fclose(f);

    printf("Users loaded: %d\n", users_information.length);
    for (int i = 0; i < users_information.length; i++) {
        printf("ID %d: %s %s %s, operations: %d\n",
               users_information.users[i]->id,
               users_information.users[i]->surname,
               users_information.users[i]->name,
               users_information.users[i]->father_name,
               users_information.users[i]->count);
    }

    track *users_tracking = calloc((size_t)users_information.length, sizeof(*users_tracking));

    if (users_information.length > 0 && users_tracking == NULL) {
        free_users(&users_information);
        return 1;
    }
    tracking_outflows(users_information.users, users_information.length, users_tracking,
                          start_day, start_month, start_year,
                          end_day, end_month, end_year);
    double max_summa = -INFINITY;
    for (int i = 0; i < users_information.length; i++) {
        if (users_tracking[i].summa > max_summa) {
            max_summa = users_tracking[i].summa;
        }
    }
    for (int i = 0; i < users_information.length; i++) {
        if (users_tracking[i].summa == max_summa) {
            printf("User id: %d\nUser name: %s %s %s\nUser outflow summa: %lf\n",
                   users_tracking[i].id, users_information.users[i]->surname, users_information.users[i]->name,
                   users_information.users[i]->father_name, users_tracking[i].summa / 100.0);
        }
    }
    free(users_tracking);
    free_users(&users_information);
    return 0;
}
