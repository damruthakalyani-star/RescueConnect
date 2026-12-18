#include "models.h"

#define HISTORY_FILE "data/history.txt"

static Activity *hist_head = NULL;
static Activity *hist_tail = NULL;
static int next_hist_id = 1;

static void append_activity_node(int id, const char *module, const char *desc, const char *dt) {
    Activity *node = (Activity *)malloc(sizeof(Activity));
    if (!node) return;
    node->id = id;
    strncpy(node->module, module, sizeof(node->module) - 1);
    node->module[sizeof(node->module) - 1] = '\0';
    strncpy(node->description, desc, sizeof(node->description) - 1);
    node->description[sizeof(node->description) - 1] = '\0';
    strncpy(node->datetime, dt, sizeof(node->datetime) - 1);
    node->datetime[sizeof(node->datetime) - 1] = '\0';
    node->prev = hist_tail;
    node->next = NULL;

    if (hist_tail) {
        hist_tail->next = node;
    } else {
        hist_head = node;
    }
    hist_tail = node;
}

void history_load(void) {
    FILE *fp = fopen(HISTORY_FILE, "r");
    if (!fp) {
        fp = fopen(HISTORY_FILE, "w");
        if (fp) fclose(fp);
        return;
    }
    char line[512];
    while (fgets(line, sizeof(line), fp)) {
        line[strcspn(line, "\r\n")] = '\0';
        if (line[0] == '\0') continue;
        int id = 0;
        char mod[64] = "", desc[MAX_DESC] = "", dt[64] = "";
        if (sscanf(line, "%d|%63[^|]|%255[^|]|%63[^\n]", &id, mod, desc, dt) == 4) {
            append_activity_node(id, mod, desc, dt);
            if (id >= next_hist_id) next_hist_id = id + 1;
        }
    }
    fclose(fp);
}

void history_save(void) {
    FILE *fp = fopen(HISTORY_FILE, "w");
    if (!fp) return;
    Activity *curr = hist_head;
    while (curr) {
        fprintf(fp, "%d|%s|%s|%s\n", curr->id, curr->module, curr->description, curr->datetime);
        curr = curr->next;
    }
    fclose(fp);
}

void history_add(const char *module, const char *description) {
    char mod_buf[64], desc_buf[MAX_DESC], dt[64];
    strncpy(mod_buf, module, sizeof(mod_buf) - 1);
    mod_buf[sizeof(mod_buf) - 1] = '\0';
    strncpy(desc_buf, description, sizeof(desc_buf) - 1);
    desc_buf[sizeof(desc_buf) - 1] = '\0';
    sanitize_field(mod_buf);
    sanitize_field(desc_buf);
    get_current_datetime(dt, sizeof(dt));

    append_activity_node(next_hist_id++, mod_buf, desc_buf, dt);
    history_save();
}

int history_count(void) {
    int count = 0;
    Activity *curr = hist_head;
    while (curr) {
        count++;
        curr = curr->next;
    }
    return count;
}

void history_to_json(char *buf, size_t size, int newest_first, int limit) {
    size_t pos = 0;
    pos += snprintf(buf + pos, size - pos, "[");
    Activity *curr = newest_first ? hist_tail : hist_head;
    int first = 1;
    int count = 0;

    while (curr && (limit <= 0 || count < limit)) {
        char mod_esc[128], desc_esc[512], dt_esc[128];
        json_escape(curr->module, mod_esc, sizeof(mod_esc));
        json_escape(curr->description, desc_esc, sizeof(desc_esc));
        json_escape(curr->datetime, dt_esc, sizeof(dt_esc));

        int written = snprintf(buf + pos, size - pos,
            "%s{\"id\":%d,\"module\":\"%s\",\"description\":\"%s\",\"datetime\":\"%s\"}",
            first ? "" : ",", curr->id, mod_esc, desc_esc, dt_esc);
        if (written < 0 || pos + (size_t)written >= size - 2) break;
        pos += (size_t)written;
        first = 0;
        count++;
        curr = newest_first ? curr->prev : curr->next;
    }
    snprintf(buf + pos, size - pos, "]");
}
