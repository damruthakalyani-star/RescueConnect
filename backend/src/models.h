#ifndef MODELS_H
#define MODELS_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define MAX_STR 128
#define MAX_DESC 256
#define DATA_DIR "data"

/* ---------------- 1. RESOURCE (Singly Linked List) ---------------- */
typedef struct Resource {
    int id;
    char name[MAX_STR];
    char category[MAX_STR]; /* Food, Water, Medicine, Clothing, Shelter, Rescue Equipment */
    int quantity;
    char location[MAX_STR];
    struct Resource *next;
} Resource;

/* ---------------- 2. EMERGENCY REQUEST (Priority Queue) ---------------- */
/* Priority: 1=Critical, 2=High, 3=Medium, 4=Low */
typedef struct Request {
    int id;
    char person_name[MAX_STR];
    char required_resource[MAX_STR];
    int quantity;
    char location[MAX_STR];
    char contact[MAX_STR];
    char priority[32];     /* Critical, High, Medium, Low */
    int priority_val;      /* 1..4 for ordering */
    char status[32];       /* Pending, In Progress, Completed */
    char datetime[64];
    struct Request *next;
} Request;

/* ---------------- 3. VOLUNTEER (Circular Linked List) ---------------- */
typedef struct Volunteer {
    int id;
    char name[MAX_STR];
    char phone[MAX_STR];
    char skills[MAX_STR];
    char location[MAX_STR];
    int available;         /* 1 = Available, 0 = Unavailable */
    struct Volunteer *next;
} Volunteer;

/* ---------------- 4. ACTIVITY HISTORY (Doubly Linked List) ---------------- */
typedef struct Activity {
    int id;
    char description[MAX_DESC];
    char module[64];       /* Resources, Requests, Volunteers, System */
    char datetime[64];
    struct Activity *prev;
    struct Activity *next;
} Activity;

/* Helper utilities */
void get_current_datetime(char *buf, size_t size);
void json_escape(const char *src, char *dst, size_t dst_size);
void sanitize_field(char *str);

/* History functions (used by all modules) */
void history_load(void);
void history_save(void);
void history_add(const char *module, const char *description);
void history_to_json(char *buf, size_t size, int newest_first, int limit);
int history_count(void);

/* Resource functions (Singly Linked List) */
void resources_load(void);
void resources_save(void);
int resources_add(const char *name, const char *category, int quantity, const char *location);
int resources_update(int id, const char *name, const char *category, int quantity, const char *location);
int resources_update_qty(int id, int quantity);
int resources_delete(int id);
void resources_to_json(char *buf, size_t size, const char *search);
int resources_count(void);

/* Request functions (Priority Queue) */
void requests_load(void);
void requests_save(void);
int requests_add(const char *person_name, const char *required_resource, int quantity,
                 const char *location, const char *contact, const char *priority);
int requests_process_next(Request *out_req);
int requests_update_status(int id, const char *status);
int requests_delete(int id);
void requests_to_json(char *buf, size_t size, const char *search, int limit);
void requests_stats(int *total, int *pending, int *critical, int *completed);

/* Volunteer functions (Circular Linked List) */
void volunteers_load(void);
void volunteers_save(void);
int volunteers_add(int id, const char *name, const char *phone, const char *skills, const char *location, int available);
int volunteers_update(int id, const char *name, const char *phone, const char *skills, const char *location, int available);
int volunteers_delete(int id);
int volunteers_assign_next(Volunteer *out_vol);
void volunteers_to_json(char *buf, size_t size, const char *search);
int volunteers_available_count(void);

#endif
