#include "models.h"

#define REQUESTS_FILE "data/requests.txt"

extern int str_icontains(const char *haystack, const char *needle);

static Request *req_head = NULL;
static int next_req_id = 1;

static int get_priority_val(const char *p) {
    if (str_icontains(p, "Critical")) return 1;
    if (str_icontains(p, "High")) return 2;
    if (str_icontains(p, "Medium")) return 3;
    return 4; /* Low */
}

/* Insert into Priority Queue: smaller priority_val first, FIFO for equal priority */
static void enqueue_request_node(Request *node) {
    node->next = NULL;
    if (!req_head || node->priority_val < req_head->priority_val) {
        node->next = req_head;
        req_head = node;
        return;
    }
    Request *curr = req_head;
    while (curr->next && curr->next->priority_val <= node->priority_val) {
        curr = curr->next;
    }
    node->next = curr->next;
    curr->next = node;
}

void requests_load(void) {
    FILE *fp = fopen(REQUESTS_FILE, "r");
    if (!fp) {
        fp = fopen(REQUESTS_FILE, "w");
        if (fp) fclose(fp);
        return;
    }
    char line[1024];
    while (fgets(line, sizeof(line), fp)) {
        line[strcspn(line, "\r\n")] = '\0';
        if (line[0] == '\0') continue;
        Request *node = (Request *)malloc(sizeof(Request));
        if (!node) continue;
        memset(node, 0, sizeof(Request));
        if (sscanf(line, "%d|%127[^|]|%127[^|]|%d|%127[^|]|%127[^|]|%31[^|]|%31[^|]|%63[^\n]",
                   &node->id, node->person_name, node->required_resource, &node->quantity,
                   node->location, node->contact, node->priority, node->status, node->datetime) == 9) {
            node->priority_val = get_priority_val(node->priority);
            enqueue_request_node(node);
            if (node->id >= next_req_id) next_req_id = node->id + 1;
        } else {
            free(node);
        }
    }
    fclose(fp);
}

void requests_save(void) {
    FILE *fp = fopen(REQUESTS_FILE, "w");
    if (!fp) return;
    Request *curr = req_head;
    while (curr) {
        fprintf(fp, "%d|%s|%s|%d|%s|%s|%s|%s|%s\n",
                curr->id, curr->person_name, curr->required_resource, curr->quantity,
                curr->location, curr->contact, curr->priority, curr->status, curr->datetime);
        curr = curr->next;
    }
    fclose(fp);
}

int requests_add(const char *person_name, const char *required_resource, int quantity,
                 const char *location, const char *contact, const char *priority) {
    Request *node = (Request *)malloc(sizeof(Request));
    if (!node) return -1;
    memset(node, 0, sizeof(Request));

    node->id = next_req_id++;
    strncpy(node->person_name, person_name, MAX_STR - 1);
    strncpy(node->required_resource, required_resource, MAX_STR - 1);
    node->quantity = quantity < 1 ? 1 : quantity;
    strncpy(node->location, location, MAX_STR - 1);
    strncpy(node->contact, contact, MAX_STR - 1);
    strncpy(node->priority, priority, sizeof(node->priority) - 1);
    strcpy(node->status, "Pending");
    get_current_datetime(node->datetime, sizeof(node->datetime));

    sanitize_field(node->person_name);
    sanitize_field(node->required_resource);
    sanitize_field(node->location);
    sanitize_field(node->contact);
    sanitize_field(node->priority);
    node->priority_val = get_priority_val(node->priority);

    enqueue_request_node(node);
    requests_save();

    char desc[MAX_DESC];
    snprintf(desc, sizeof(desc), "New %s request #%d by %s for %d x %s (%s)",
             node->priority, node->id, node->person_name, node->quantity, node->required_resource, node->location);
    history_add("Requests", desc);
    return node->id;
}

int requests_process_next(Request *out_req) {
    Request *curr = req_head;
    while (curr) {
        if (strcmp(curr->status, "Pending") == 0) {
            strcpy(curr->status, "In Progress");
            if (out_req) *out_req = *curr;
            requests_save();

            char desc[MAX_DESC];
            snprintf(desc, sizeof(desc), "Processed next (%s) request #%d for %s",
                     curr->priority, curr->id, curr->person_name);
            history_add("Requests", desc);
            return 1;
        }
        curr = curr->next;
    }
    return 0;
}

int requests_update_status(int id, const char *status) {
    Request *curr = req_head;
    while (curr) {
        if (curr->id == id) {
            strncpy(curr->status, status, sizeof(curr->status) - 1);
            curr->status[sizeof(curr->status) - 1] = '\0';
            sanitize_field(curr->status);
            requests_save();

            char desc[MAX_DESC];
            snprintf(desc, sizeof(desc), "Updated request #%d status to %s", id, curr->status);
            history_add("Requests", desc);
            return 1;
        }
        curr = curr->next;
    }
    return 0;
}

int requests_delete(int id) {
    Request *curr = req_head;
    Request *prev = NULL;
    while (curr) {
        if (curr->id == id) {
            if (prev) prev->next = curr->next;
            else req_head = curr->next;

            char desc[MAX_DESC];
            snprintf(desc, sizeof(desc), "Deleted request #%d (%s)", id, curr->person_name);
            free(curr);
            requests_save();
            history_add("Requests", desc);
            return 1;
        }
        prev = curr;
        curr = curr->next;
    }
    return 0;
}

void requests_stats(int *total, int *pending, int *critical, int *completed) {
    int t = 0, p = 0, c = 0, comp = 0;
    Request *curr = req_head;
    while (curr) {
        t++;
        if (strcmp(curr->status, "Pending") == 0) p++;
        if (strcmp(curr->status, "Completed") == 0) comp++;
        if (curr->priority_val == 1 && strcmp(curr->status, "Completed") != 0) c++;
        curr = curr->next;
    }
    if (total) *total = t;
    if (pending) *pending = p;
    if (critical) *critical = c;
    if (completed) *completed = comp;
}

void requests_to_json(char *buf, size_t size, const char *search, int limit) {
    size_t pos = 0;
    pos += snprintf(buf + pos, size - pos, "[");
    Request *curr = req_head;
    int first = 1;
    int count = 0;

    while (curr && (limit <= 0 || count < limit)) {
        char id_str[16];
        snprintf(id_str, sizeof(id_str), "%d", curr->id);
        int match = (!search || search[0] == '\0') ||
                    str_icontains(curr->person_name, search) ||
                    str_icontains(curr->required_resource, search) ||
                    str_icontains(curr->location, search) ||
                    str_icontains(curr->priority, search) ||
                    str_icontains(curr->status, search) ||
                    str_icontains(id_str, search);
        if (match) {
            char p_esc[256], r_esc[256], l_esc[256], c_esc[256], pr_esc[64], s_esc[64], dt_esc[128];
            json_escape(curr->person_name, p_esc, sizeof(p_esc));
            json_escape(curr->required_resource, r_esc, sizeof(r_esc));
            json_escape(curr->location, l_esc, sizeof(l_esc));
            json_escape(curr->contact, c_esc, sizeof(c_esc));
            json_escape(curr->priority, pr_esc, sizeof(pr_esc));
            json_escape(curr->status, s_esc, sizeof(s_esc));
            json_escape(curr->datetime, dt_esc, sizeof(dt_esc));

            int written = snprintf(buf + pos, size - pos,
                "%s{\"id\":%d,\"person_name\":\"%s\",\"required_resource\":\"%s\",\"quantity\":%d,"
                "\"location\":\"%s\",\"contact\":\"%s\",\"priority\":\"%s\",\"status\":\"%s\",\"datetime\":\"%s\"}",
                first ? "" : ",", curr->id, p_esc, r_esc, curr->quantity, l_esc, c_esc, pr_esc, s_esc, dt_esc);
            if (written < 0 || pos + (size_t)written >= size - 2) break;
            pos += (size_t)written;
            first = 0;
            count++;
        }
        curr = curr->next;
    }
    snprintf(buf + pos, size - pos, "]");
}
