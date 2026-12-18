#include "models.h"

#define VOLUNTEERS_FILE "data/volunteers.txt"

extern int str_icontains(const char *haystack, const char *needle);

static Volunteer *vol_head = NULL;
static Volunteer *vol_rr_curr = NULL;
static int next_vol_id = 1;

static int volunteer_phone_exists(const char *phone);

static int append_volunteer_node(int id, const char *name, const char *phone,
                                 const char *skills, const char *location, int available) {
    Volunteer *node = (Volunteer *)malloc(sizeof(Volunteer));
    if (!node) return 0;
    node->id = id;
    strncpy(node->name, name, MAX_STR - 1); node->name[MAX_STR - 1] = '\0';
    strncpy(node->phone, phone, MAX_STR - 1); node->phone[MAX_STR - 1] = '\0';
    strncpy(node->skills, skills, MAX_STR - 1); node->skills[MAX_STR - 1] = '\0';
    strncpy(node->location, location, MAX_STR - 1); node->location[MAX_STR - 1] = '\0';
    node->available = available ? 1 : 0;

    if (!vol_head) {
        vol_head = node;
        node->next = vol_head;
        vol_rr_curr = vol_head;
    } else {
        Volunteer *tail = vol_head;
        while (tail->next != vol_head) {
            tail = tail->next;
        }
        tail->next = node;
        node->next = vol_head;
    }
    return 1;
}

void volunteers_load(void) {
    FILE *fp = fopen(VOLUNTEERS_FILE, "r");
    if (!fp) {
        fp = fopen(VOLUNTEERS_FILE, "w");
        if (fp) fclose(fp);
        return;
    }
    char line[1024];
    while (fgets(line, sizeof(line), fp)) {
        line[strcspn(line, "\r\n")] = '\0';
        if (line[0] == '\0') continue;
        int id = 0, avail = 1;
        char name[MAX_STR] = "", phone[MAX_STR] = "", skills[MAX_STR] = "", loc[MAX_STR] = "";
        if (sscanf(line, "%d|%127[^|]|%127[^|]|%127[^|]|%127[^|]|%d",
                   &id, name, phone, skills, loc, &avail) == 6) {
            if (!volunteer_phone_exists(phone)) {
                append_volunteer_node(id, name, phone, skills, loc, avail);
            }
            if (id >= next_vol_id) next_vol_id = id + 1;
        }
    }
    fclose(fp);
}

void volunteers_save(void) {
    FILE *fp = fopen(VOLUNTEERS_FILE, "w");
    if (!fp) return;
    if (vol_head) {
        Volunteer *curr = vol_head;
        do {
            fprintf(fp, "%d|%s|%s|%s|%s|%d\n",
                    curr->id, curr->name, curr->phone, curr->skills, curr->location, curr->available);
            curr = curr->next;
        } while (curr != vol_head);
    }
    fclose(fp);
}

static void trim_whitespace(char *str) {
    if (!str) return;
    char *start = str;
    while (*start == ' ' || *start == '\t' || *start == '\r' || *start == '\n') start++;
    if (start != str) memmove(str, start, strlen(start) + 1);
    size_t len = strlen(str);
    while (len > 0 && (str[len - 1] == ' ' || str[len - 1] == '\t' || str[len - 1] == '\r' || str[len - 1] == '\n')) {
        str[--len] = '\0';
    }
}

/* Traverse the complete Circular Singly Linked List using do-while to check for duplicate phone number */
static int volunteer_phone_exists(const char *phone) {
    if (!vol_head) return 0;
    char norm[MAX_STR];
    strncpy(norm, phone, MAX_STR - 1); norm[MAX_STR - 1] = '\0';
    trim_whitespace(norm);
    Volunteer *curr = vol_head;
    do {
        if (strcmp(curr->phone, norm) == 0) return 1;
        curr = curr->next;
    } while (curr != vol_head);
    return 0;
}

/* Traverse the complete Circular Singly Linked List using do-while to check for duplicate ID */
static int volunteer_id_exists(int id) {
    if (!vol_head) return 0;
    Volunteer *curr = vol_head;
    do {
        if (curr->id == id) return 1;
        curr = curr->next;
    } while (curr != vol_head);
    return 0;
}

int volunteers_add(int id, const char *name, const char *phone, const char *skills, const char *location, int available) {
    char n[MAX_STR], p[MAX_STR], s[MAX_STR], l[MAX_STR];
    strncpy(n, name, MAX_STR - 1); n[MAX_STR - 1] = '\0';
    strncpy(p, phone, MAX_STR - 1); p[MAX_STR - 1] = '\0';
    strncpy(s, skills, MAX_STR - 1); s[MAX_STR - 1] = '\0';
    strncpy(l, location, MAX_STR - 1); l[MAX_STR - 1] = '\0';
    sanitize_field(n); sanitize_field(p); sanitize_field(s); sanitize_field(l);
    trim_whitespace(n); trim_whitespace(p); trim_whitespace(s); trim_whitespace(l);

    /* Reject duplicate phone number before generating a new Volunteer ID */
    if (volunteer_phone_exists(p)) {
        return -1;
    }

    if (id <= 0) {
        id = next_vol_id++;
    } else if (volunteer_id_exists(id)) {
        return -1;
    } else if (id >= next_vol_id) {
        next_vol_id = id + 1;
    }

    if (!append_volunteer_node(id, n, p, s, l, available)) {
        return -2; /* Memory allocation failure */
    }
    volunteers_save();

    char desc[MAX_DESC];
    snprintf(desc, sizeof(desc), "Added volunteer #%d: %s (%s) at %s", id, n, s, l);
    history_add("Volunteers", desc);
    return id;
}

int volunteers_update(int id, const char *name, const char *phone, const char *skills, const char *location, int available) {
    if (!vol_head) return 0;

    char n[MAX_STR], p[MAX_STR], s[MAX_STR], l[MAX_STR];
    strncpy(n, name, MAX_STR - 1); n[MAX_STR - 1] = '\0';
    strncpy(p, phone, MAX_STR - 1); p[MAX_STR - 1] = '\0';
    strncpy(s, skills, MAX_STR - 1); s[MAX_STR - 1] = '\0';
    strncpy(l, location, MAX_STR - 1); l[MAX_STR - 1] = '\0';
    sanitize_field(n); sanitize_field(p); sanitize_field(s); sanitize_field(l);
    trim_whitespace(n); trim_whitespace(p); trim_whitespace(s); trim_whitespace(l);

    /* Check if another volunteer already uses this phone number */
    Volunteer *check = vol_head;
    do {
        if (check->id != id && strcmp(check->phone, p) == 0) {
            return -1; /* Duplicate phone number */
        }
        check = check->next;
    } while (check != vol_head);

    Volunteer *curr = vol_head;
    do {
        if (curr->id == id) {
            strcpy(curr->name, n);
            strcpy(curr->phone, p);
            strcpy(curr->skills, s);
            strcpy(curr->location, l);
            curr->available = available ? 1 : 0;
            volunteers_save();

            char desc[MAX_DESC];
            snprintf(desc, sizeof(desc), "Updated volunteer #%d: %s (%s)", id, n, curr->available ? "Available" : "Unavailable");
            history_add("Volunteers", desc);
            return 1;
        }
        curr = curr->next;
    } while (curr != vol_head);
    return 0;
}

int volunteers_delete(int id) {
    if (!vol_head) return 0;
    Volunteer *curr = vol_head;
    Volunteer *prev = NULL;

    /* Find tail first so we can update head->next if needed */
    Volunteer *tail = vol_head;
    while (tail->next != vol_head) {
        tail = tail->next;
    }

    do {
        if (curr->id == id) {
            char desc[MAX_DESC];
            snprintf(desc, sizeof(desc), "Deleted volunteer #%d: %s", id, curr->name);

            if (curr->next == curr) {
                /* Only one node */
                vol_head = NULL;
                vol_rr_curr = NULL;
            } else {
                if (curr == vol_head) {
                    vol_head = curr->next;
                    tail->next = vol_head;
                } else {
                    prev->next = curr->next;
                }
                if (vol_rr_curr == curr) {
                    vol_rr_curr = curr->next;
                }
            }
            free(curr);
            volunteers_save();
            history_add("Volunteers", desc);
            return 1;
        }
        prev = curr;
        curr = curr->next;
    } while (curr != vol_head);
    return 0;
}

/* Round-robin assignment skipping unavailable volunteers */
int volunteers_assign_next(Volunteer *out_vol) {
    if (!vol_head) return 0;
    if (!vol_rr_curr) vol_rr_curr = vol_head;

    Volunteer *start = vol_rr_curr;
    Volunteer *curr = start;
    do {
        if (curr->available) {
            if (out_vol) *out_vol = *curr;
            vol_rr_curr = curr->next;

            char desc[MAX_DESC];
            snprintf(desc, sizeof(desc), "Assigned volunteer #%d (%s) via round-robin", curr->id, curr->name);
            history_add("Volunteers", desc);
            return 1;
        }
        curr = curr->next;
    } while (curr != start);

    return 0; /* No available volunteers */
}

int volunteers_available_count(void) {
    if (!vol_head) return 0;
    int count = 0;
    Volunteer *curr = vol_head;
    do {
        if (curr->available) count++;
        curr = curr->next;
    } while (curr != vol_head);
    return count;
}

void volunteers_to_json(char *buf, size_t size, const char *search) {
    size_t pos = 0;
    pos += snprintf(buf + pos, size - pos, "[");
    if (vol_head) {
        Volunteer *curr = vol_head;
        int first = 1;
        do {
            char id_str[16];
            snprintf(id_str, sizeof(id_str), "%d", curr->id);
            int match = (!search || search[0] == '\0') ||
                        str_icontains(curr->name, search) ||
                        str_icontains(curr->skills, search) ||
                        str_icontains(curr->location, search) ||
                        str_icontains(curr->phone, search) ||
                        str_icontains(id_str, search);
            if (match) {
                char n_esc[256], p_esc[256], s_esc[256], l_esc[256];
                json_escape(curr->name, n_esc, sizeof(n_esc));
                json_escape(curr->phone, p_esc, sizeof(p_esc));
                json_escape(curr->skills, s_esc, sizeof(s_esc));
                json_escape(curr->location, l_esc, sizeof(l_esc));

                int written = snprintf(buf + pos, size - pos,
                    "%s{\"id\":%d,\"name\":\"%s\",\"phone\":\"%s\",\"skills\":\"%s\",\"location\":\"%s\",\"available\":%s}",
                    first ? "" : ",", curr->id, n_esc, p_esc, s_esc, l_esc, curr->available ? "true" : "false");
                if (written < 0 || pos + (size_t)written >= size - 2) break;
                pos += (size_t)written;
                first = 0;
            }
            curr = curr->next;
        } while (curr != vol_head);
    }
    snprintf(buf + pos, size - pos, "]");
}
