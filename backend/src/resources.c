#include "models.h"

#define RESOURCES_FILE "data/resources.txt"

extern int str_icontains(const char *haystack, const char *needle);

static Resource *res_head = NULL;
static int next_res_id = 1;

static void append_resource_node(int id, const char *name, const char *category, int quantity, const char *location) {
    Resource *node = (Resource *)malloc(sizeof(Resource));
    if (!node) return;
    node->id = id;
    strncpy(node->name, name, MAX_STR - 1);
    node->name[MAX_STR - 1] = '\0';
    strncpy(node->category, category, MAX_STR - 1);
    node->category[MAX_STR - 1] = '\0';
    node->quantity = quantity < 0 ? 0 : quantity;
    strncpy(node->location, location, MAX_STR - 1);
    node->location[MAX_STR - 1] = '\0';
    node->next = NULL;

    if (!res_head) {
        res_head = node;
    } else {
        Resource *curr = res_head;
        while (curr->next) curr = curr->next;
        curr->next = node;
    }
}

void resources_load(void) {
    FILE *fp = fopen(RESOURCES_FILE, "r");
    if (!fp) {
        fp = fopen(RESOURCES_FILE, "w");
        if (fp) fclose(fp);
        return;
    }
    char line[512];
    while (fgets(line, sizeof(line), fp)) {
        line[strcspn(line, "\r\n")] = '\0';
        if (line[0] == '\0') continue;
        int id = 0, qty = 0;
        char name[MAX_STR] = "", cat[MAX_STR] = "", loc[MAX_STR] = "";
        if (sscanf(line, "%d|%127[^|]|%127[^|]|%d|%127[^\n]", &id, name, cat, &qty, loc) == 5) {
            append_resource_node(id, name, cat, qty, loc);
            if (id >= next_res_id) next_res_id = id + 1;
        }
    }
    fclose(fp);
}

void resources_save(void) {
    FILE *fp = fopen(RESOURCES_FILE, "w");
    if (!fp) return;
    Resource *curr = res_head;
    while (curr) {
        fprintf(fp, "%d|%s|%s|%d|%s\n", curr->id, curr->name, curr->category, curr->quantity, curr->location);
        curr = curr->next;
    }
    fclose(fp);
}

static int resource_exists(const char *name, const char *category, const char *location) {
    Resource *curr = res_head;
    while (curr) {
        if (str_icontains(curr->name, name) && strlen(curr->name) == strlen(name) &&
            str_icontains(curr->category, category) && strlen(curr->category) == strlen(category) &&
            str_icontains(curr->location, location) && strlen(curr->location) == strlen(location)) {
            return 1;
        }
        curr = curr->next;
    }
    return 0;
}

int resources_add(const char *name, const char *category, int quantity, const char *location) {
    char n[MAX_STR], c[MAX_STR], l[MAX_STR];
    strncpy(n, name, MAX_STR - 1); n[MAX_STR - 1] = '\0';
    strncpy(c, category, MAX_STR - 1); c[MAX_STR - 1] = '\0';
    strncpy(l, location, MAX_STR - 1); l[MAX_STR - 1] = '\0';
    sanitize_field(n); sanitize_field(c); sanitize_field(l);

    if (n[0] == '\0' || l[0] == '\0' || quantity < 0) {
        return -2; /* Invalid input */
    }
    if (resource_exists(n, c, l)) {
        return -1; /* Duplicate resource */
    }

    int id = next_res_id++;
    append_resource_node(id, n, c, quantity, l);
    resources_save();

    char desc[MAX_DESC];
    snprintf(desc, sizeof(desc), "Added resource #%d: %s (%s, Qty: %d) at %s", id, n, c, quantity, l);
    history_add("Resources", desc);
    return id;
}

int resources_update(int id, const char *name, const char *category, int quantity, const char *location) {
    Resource *curr = res_head;
    while (curr) {
        if (curr->id == id) {
            char n[MAX_STR], c[MAX_STR], l[MAX_STR];
            strncpy(n, name, MAX_STR - 1); n[MAX_STR - 1] = '\0';
            strncpy(c, category, MAX_STR - 1); c[MAX_STR - 1] = '\0';
            strncpy(l, location, MAX_STR - 1); l[MAX_STR - 1] = '\0';
            sanitize_field(n); sanitize_field(c); sanitize_field(l);

            strcpy(curr->name, n);
            strcpy(curr->category, c);
            curr->quantity = quantity < 0 ? 0 : quantity;
            strcpy(curr->location, l);
            resources_save();

            char desc[MAX_DESC];
            snprintf(desc, sizeof(desc), "Updated resource #%d: %s (Qty: %d)", id, n, curr->quantity);
            history_add("Resources", desc);
            return 1;
        }
        curr = curr->next;
    }
    return 0;
}

int resources_update_qty(int id, int quantity) {
    Resource *curr = res_head;
    while (curr) {
        if (curr->id == id) {
            curr->quantity = quantity < 0 ? 0 : quantity;
            resources_save();

            char desc[MAX_DESC];
            snprintf(desc, sizeof(desc), "Updated quantity for resource #%d (%s) to %d", id, curr->name, curr->quantity);
            history_add("Resources", desc);
            return 1;
        }
        curr = curr->next;
    }
    return 0;
}

int resources_delete(int id) {
    Resource *curr = res_head;
    Resource *prev = NULL;
    while (curr) {
        if (curr->id == id) {
            if (prev) prev->next = curr->next;
            else res_head = curr->next;

            char desc[MAX_DESC];
            snprintf(desc, sizeof(desc), "Deleted resource #%d: %s", id, curr->name);
            free(curr);
            resources_save();
            history_add("Resources", desc);
            return 1;
        }
        prev = curr;
        curr = curr->next;
    }
    return 0;
}

int resources_count(void) {
    int count = 0;
    Resource *curr = res_head;
    while (curr) {
        count++;
        curr = curr->next;
    }
    return count;
}

void resources_to_json(char *buf, size_t size, const char *search) {
    size_t pos = 0;
    pos += snprintf(buf + pos, size - pos, "[");
    Resource *curr = res_head;
    int first = 1;

    while (curr) {
        char id_str[16];
        snprintf(id_str, sizeof(id_str), "%d", curr->id);
        int match = (!search || search[0] == '\0') ||
                    str_icontains(curr->name, search) ||
                    str_icontains(curr->category, search) ||
                    str_icontains(curr->location, search) ||
                    str_icontains(id_str, search);
        if (match) {
            char n_esc[256], c_esc[256], l_esc[256];
            json_escape(curr->name, n_esc, sizeof(n_esc));
            json_escape(curr->category, c_esc, sizeof(c_esc));
            json_escape(curr->location, l_esc, sizeof(l_esc));

            int written = snprintf(buf + pos, size - pos,
                "%s{\"id\":%d,\"name\":\"%s\",\"category\":\"%s\",\"quantity\":%d,\"location\":\"%s\"}",
                first ? "" : ",", curr->id, n_esc, c_esc, curr->quantity, l_esc);
            if (written < 0 || pos + (size_t)written >= size - 2) break;
            pos += (size_t)written;
            first = 0;
        }
        curr = curr->next;
    }
    snprintf(buf + pos, size - pos, "]");
}
