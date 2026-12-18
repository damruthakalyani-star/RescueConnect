#define _WIN32_WINNT 0x0501
#include <winsock2.h>
#include <ws2tcpip.h>
#include <direct.h>
#include "models.h"

#define PORT 8080
#define REQ_BUF_SIZE 16384
#define RESP_BUF_SIZE 65536

/* Simple JSON field extractors */
static int json_get_string(const char *json, const char *key, char *out, size_t out_size) {
    char pattern[128];
    snprintf(pattern, sizeof(pattern), "\"%s\"", key);
    const char *p = strstr(json, pattern);
    if (!p) return 0;
    p += strlen(pattern);
    while (*p == ' ' || *p == '\t' || *p == ':') p++;
    if (*p != '"') return 0;
    p++;
    size_t i = 0;
    while (*p != '\0' && *p != '"' && i + 1 < out_size) {
        if (*p == '\\' && *(p + 1) != '\0') {
            p++;
        }
        out[i++] = *p++;
    }
    out[i] = '\0';
    return 1;
}

static int json_get_int(const char *json, const char *key, int *out) {
    char pattern[128];
    snprintf(pattern, sizeof(pattern), "\"%s\"", key);
    const char *p = strstr(json, pattern);
    if (!p) return 0;
    p += strlen(pattern);
    while (*p == ' ' || *p == '\t' || *p == ':') p++;
    if (*p == '\0') return 0;
    if (strncmp(p, "true", 4) == 0) { *out = 1; return 1; }
    if (strncmp(p, "false", 5) == 0) { *out = 0; return 1; }
    *out = atoi(p);
    return 1;
}

/* URL decode helper for query params */
static void url_decode(const char *src, char *dst, size_t dst_size) {
    size_t i = 0;
    while (*src && i + 1 < dst_size) {
        if (*src == '%' && src[1] && src[2]) {
            char hex[3] = { src[1], src[2], '\0' };
            dst[i++] = (char)strtol(hex, NULL, 16);
            src += 3;
        } else if (*src == '+') {
            dst[i++] = ' ';
            src++;
        } else {
            dst[i++] = *src++;
        }
    }
    dst[i] = '\0';
}

static void get_query_param(const char *query, const char *key, char *out, size_t out_size) {
    out[0] = '\0';
    if (!query || !*query) return;
    size_t klen = strlen(key);
    const char *p = query;
    while (*p) {
        if (strncmp(p, key, klen) == 0 && p[klen] == '=') {
            p += klen + 1;
            const char *end = strchr(p, '&');
            size_t len = end ? (size_t)(end - p) : strlen(p);
            char raw[256];
            if (len >= sizeof(raw)) len = sizeof(raw) - 1;
            strncpy(raw, p, len);
            raw[len] = '\0';
            url_decode(raw, out, out_size);
            return;
        }
        const char *next = strchr(p, '&');
        if (!next) break;
        p = next + 1;
    }
}

static void send_http_response(SOCKET client, int status_code, const char *status_text, const char *body) {
    char header[1024];
    size_t body_len = body ? strlen(body) : 0;
    int hlen = snprintf(header, sizeof(header),
        "HTTP/1.1 %d %s\r\n"
        "Content-Type: application/json\r\n"
        "Cache-Control: no-store, no-cache, must-revalidate\r\n"
        "Pragma: no-cache\r\n"
        "Access-Control-Allow-Origin: *\r\n"
        "Access-Control-Allow-Methods: GET, POST, PUT, DELETE, OPTIONS\r\n"
        "Access-Control-Allow-Headers: Content-Type\r\n"
        "Content-Length: %u\r\n"
        "Connection: close\r\n\r\n",
        status_code, status_text, (unsigned int)body_len);
    send(client, header, hlen, 0);
    if (body_len > 0) {
        send(client, body, (int)body_len, 0);
    }
}

static void handle_client(SOCKET client) {
    char *req = (char *)malloc(REQ_BUF_SIZE);
    char *resp = (char *)malloc(RESP_BUF_SIZE);
    if (!req || !resp) {
        free(req); free(resp);
        closesocket(client);
        return;
    }

    int total_read = 0;
    int bytes = recv(client, req, REQ_BUF_SIZE - 1, 0);
    if (bytes <= 0) {
        free(req); free(resp);
        closesocket(client);
        return;
    }
    total_read = bytes;
    req[total_read] = '\0';

    /* If Content-Length is larger than initial recv, read remaining body */
    char *cl_hdr = strstr(req, "Content-Length:");
    if (!cl_hdr) cl_hdr = strstr(req, "content-length:");
    char *body_start = strstr(req, "\r\n\r\n");
    if (cl_hdr && body_start) {
        int content_len = atoi(cl_hdr + 15);
        int header_len = (int)(body_start + 4 - req);
        while (total_read < header_len + content_len && total_read < REQ_BUF_SIZE - 1) {
            bytes = recv(client, req + total_read, REQ_BUF_SIZE - 1 - total_read, 0);
            if (bytes <= 0) break;
            total_read += bytes;
            req[total_read] = '\0';
        }
    }

    char method[16] = "", full_path[512] = "";
    sscanf(req, "%15s %511s", method, full_path);

    if (strcmp(method, "OPTIONS") == 0) {
        send_http_response(client, 200, "OK", "{}");
        free(req); free(resp);
        closesocket(client);
        return;
    }

    char path[256] = "", query[256] = "";
    char *qmark = strchr(full_path, '?');
    if (qmark) {
        size_t plen = (size_t)(qmark - full_path);
        if (plen >= sizeof(path)) plen = sizeof(path) - 1;
        strncpy(path, full_path, plen);
        path[plen] = '\0';
        strncpy(query, qmark + 1, sizeof(query) - 1);
        query[sizeof(query) - 1] = '\0';
    } else {
        strncpy(path, full_path, sizeof(path) - 1);
        path[sizeof(path) - 1] = '\0';
    }

    const char *body = body_start ? (body_start + 4) : "";

    /* ---------------- DASHBOARD ---------------- */
    if (strcmp(path, "/api/dashboard") == 0 && strcmp(method, "GET") == 0) {
        int total_req = 0, pending_req = 0, critical_req = 0, completed_req = 0;
        requests_stats(&total_req, &pending_req, &critical_req, &completed_req);
        int total_res = resources_count();
        int avail_vol = volunteers_available_count();

        char recent_act[16384], recent_req[16384];
        history_to_json(recent_act, sizeof(recent_act), 1, 5);
        requests_to_json(recent_req, sizeof(recent_req), "", 5);

        snprintf(resp, RESP_BUF_SIZE,
            "{\"total_resources\":%d,\"total_requests\":%d,\"pending_requests\":%d,"
            "\"critical_requests\":%d,\"available_volunteers\":%d,\"completed_requests\":%d,"
            "\"recent_activities\":%s,\"recent_requests\":%s}",
            total_res, total_req, pending_req, critical_req, avail_vol, completed_req,
            recent_act, recent_req);
        send_http_response(client, 200, "OK", resp);
    }
    /* ---------------- RESOURCES ---------------- */
    else if (strcmp(path, "/api/resources") == 0 && strcmp(method, "GET") == 0) {
        char search[128] = "";
        get_query_param(query, "search", search, sizeof(search));
        resources_to_json(resp, RESP_BUF_SIZE, search);
        send_http_response(client, 200, "OK", resp);
    }
    else if (strcmp(path, "/api/resources") == 0 && strcmp(method, "POST") == 0) {
        char name[MAX_STR] = "", cat[MAX_STR] = "", loc[MAX_STR] = "";
        int qty = 0;
        json_get_string(body, "name", name, sizeof(name));
        json_get_string(body, "category", cat, sizeof(cat));
        json_get_int(body, "quantity", &qty);
        json_get_string(body, "location", loc, sizeof(loc));

        if (name[0] == '\0' || loc[0] == '\0' || qty < 0) {
            send_http_response(client, 400, "Bad Request", "{\"error\":\"Valid resource name, location, and non-negative quantity are required\"}");
        } else {
            int id = resources_add(name, cat, qty, loc);
            if (id == -1) {
                send_http_response(client, 409, "Conflict", "{\"error\":\"Resource already exists at this location!\"}");
            } else if (id == -2) {
                send_http_response(client, 400, "Bad Request", "{\"error\":\"Invalid resource details\"}");
            } else {
                snprintf(resp, RESP_BUF_SIZE, "{\"message\":\"Resource added\",\"id\":%d}", id);
                send_http_response(client, 201, "Created", resp);
            }
        }
    }
    else if (strncmp(path, "/api/resources/", 15) == 0 && strcmp(method, "PUT") == 0) {
        int id = atoi(path + 15);
        char name[MAX_STR] = "", cat[MAX_STR] = "", loc[MAX_STR] = "";
        int qty = 0;
        int has_name = json_get_string(body, "name", name, sizeof(name));
        int has_qty = json_get_int(body, "quantity", &qty);
        json_get_string(body, "category", cat, sizeof(cat));
        json_get_string(body, "location", loc, sizeof(loc));

        int ok = 0;
        if (has_name) {
            ok = resources_update(id, name, cat, qty, loc);
        } else if (has_qty) {
            ok = resources_update_qty(id, qty);
        }
        if (ok) send_http_response(client, 200, "OK", "{\"message\":\"Resource updated\"}");
        else send_http_response(client, 404, "Not Found", "{\"error\":\"Resource not found\"}");
    }
    else if (strncmp(path, "/api/resources/", 15) == 0 && strcmp(method, "DELETE") == 0) {
        int id = atoi(path + 15);
        if (resources_delete(id)) send_http_response(client, 200, "OK", "{\"message\":\"Resource deleted\"}");
        else send_http_response(client, 404, "Not Found", "{\"error\":\"Resource not found\"}");
    }
    /* ---------------- REQUESTS (Priority Queue) ---------------- */
    else if (strcmp(path, "/api/requests") == 0 && strcmp(method, "GET") == 0) {
        char search[128] = "";
        get_query_param(query, "search", search, sizeof(search));
        requests_to_json(resp, RESP_BUF_SIZE, search, 0);
        send_http_response(client, 200, "OK", resp);
    }
    else if (strcmp(path, "/api/requests") == 0 && strcmp(method, "POST") == 0) {
        char person[MAX_STR] = "", res[MAX_STR] = "", loc[MAX_STR] = "", contact[MAX_STR] = "", prio[32] = "Medium";
        int qty = 1;
        json_get_string(body, "person_name", person, sizeof(person));
        json_get_string(body, "required_resource", res, sizeof(res));
        json_get_int(body, "quantity", &qty);
        json_get_string(body, "location", loc, sizeof(loc));
        json_get_string(body, "contact", contact, sizeof(contact));
        json_get_string(body, "priority", prio, sizeof(prio));

        if (person[0] == '\0' || res[0] == '\0') {
            send_http_response(client, 400, "Bad Request", "{\"error\":\"Person name and resource are required\"}");
        } else {
            int id = requests_add(person, res, qty, loc, contact, prio);
            snprintf(resp, RESP_BUF_SIZE, "{\"message\":\"Emergency request added\",\"id\":%d}", id);
            send_http_response(client, 201, "Created", resp);
        }
    }
    else if (strcmp(path, "/api/requests/process") == 0 && strcmp(method, "POST") == 0) {
        Request processed;
        if (requests_process_next(&processed)) {
            char p_esc[256], r_esc[256], pr_esc[64];
            json_escape(processed.person_name, p_esc, sizeof(p_esc));
            json_escape(processed.required_resource, r_esc, sizeof(r_esc));
            json_escape(processed.priority, pr_esc, sizeof(pr_esc));
            snprintf(resp, RESP_BUF_SIZE,
                "{\"message\":\"Processed next request\",\"request\":{\"id\":%d,\"person_name\":\"%s\","
                "\"required_resource\":\"%s\",\"priority\":\"%s\",\"status\":\"%s\"}}",
                processed.id, p_esc, r_esc, pr_esc, processed.status);
            send_http_response(client, 200, "OK", resp);
        } else {
            send_http_response(client, 200, "OK", "{\"message\":\"No pending requests to process\",\"request\":null}");
        }
    }
    else if (strncmp(path, "/api/requests/", 14) == 0 && strcmp(method, "PUT") == 0) {
        int id = atoi(path + 14);
        char status[32] = "";
        json_get_string(body, "status", status, sizeof(status));
        if (status[0] != '\0' && requests_update_status(id, status)) {
            send_http_response(client, 200, "OK", "{\"message\":\"Request status updated\"}");
        } else {
            send_http_response(client, 404, "Not Found", "{\"error\":\"Request not found\"}");
        }
    }
    else if (strncmp(path, "/api/requests/", 14) == 0 && strcmp(method, "DELETE") == 0) {
        int id = atoi(path + 14);
        if (requests_delete(id)) send_http_response(client, 200, "OK", "{\"message\":\"Request deleted\"}");
        else send_http_response(client, 404, "Not Found", "{\"error\":\"Request not found\"}");
    }
    /* ---------------- VOLUNTEERS (Circular Linked List) ---------------- */
    else if (strcmp(path, "/api/volunteers") == 0 && strcmp(method, "GET") == 0) {
        char search[128] = "";
        get_query_param(query, "search", search, sizeof(search));
        volunteers_to_json(resp, RESP_BUF_SIZE, search);
        send_http_response(client, 200, "OK", resp);
    }
    else if (strcmp(path, "/api/volunteers") == 0 && strcmp(method, "POST") == 0) {
        char name[MAX_STR] = "", phone[MAX_STR] = "", skills[MAX_STR] = "", loc[MAX_STR] = "";
        int id = 0, avail = 1;
        json_get_int(body, "id", &id);
        json_get_string(body, "name", name, sizeof(name));
        json_get_string(body, "phone", phone, sizeof(phone));
        json_get_string(body, "skills", skills, sizeof(skills));
        json_get_string(body, "location", loc, sizeof(loc));
        json_get_int(body, "available", &avail);

        if (name[0] == '\0') {
            send_http_response(client, 400, "Bad Request", "{\"error\":\"Volunteer name is required\"}");
        } else {
            int new_id = volunteers_add(id, name, phone, skills, loc, avail);
            if (new_id == -1) {
                send_http_response(client, 409, "Conflict", "{\"error\":\"Volunteer already exists! Duplicate registration is not allowed.\"}");
            } else if (new_id == -2) {
                send_http_response(client, 500, "Internal Server Error", "{\"error\":\"Memory allocation failed\"}");
            } else {
                snprintf(resp, RESP_BUF_SIZE, "{\"message\":\"Volunteer registered successfully!\",\"id\":%d}", new_id);
                send_http_response(client, 201, "Created", resp);
            }
        }
    }
    else if (strcmp(path, "/api/volunteers/assign") == 0 && strcmp(method, "POST") == 0) {
        Volunteer assigned;
        if (volunteers_assign_next(&assigned)) {
            char n_esc[256], p_esc[256], s_esc[256], l_esc[256];
            json_escape(assigned.name, n_esc, sizeof(n_esc));
            json_escape(assigned.phone, p_esc, sizeof(p_esc));
            json_escape(assigned.skills, s_esc, sizeof(s_esc));
            json_escape(assigned.location, l_esc, sizeof(l_esc));
            snprintf(resp, RESP_BUF_SIZE,
                "{\"message\":\"Volunteer assigned\",\"volunteer\":{\"id\":%d,\"name\":\"%s\","
                "\"phone\":\"%s\",\"skills\":\"%s\",\"location\":\"%s\"}}",
                assigned.id, n_esc, p_esc, s_esc, l_esc);
            send_http_response(client, 200, "OK", resp);
        } else {
            send_http_response(client, 200, "OK", "{\"message\":\"No available volunteers\",\"volunteer\":null}");
        }
    }
    else if (strncmp(path, "/api/volunteers/", 16) == 0 && strcmp(method, "PUT") == 0) {
        int id = atoi(path + 16);
        char name[MAX_STR] = "", phone[MAX_STR] = "", skills[MAX_STR] = "", loc[MAX_STR] = "";
        int avail = 1;
        json_get_string(body, "name", name, sizeof(name));
        json_get_string(body, "phone", phone, sizeof(phone));
        json_get_string(body, "skills", skills, sizeof(skills));
        json_get_string(body, "location", loc, sizeof(loc));
        json_get_int(body, "available", &avail);

        int upd = volunteers_update(id, name, phone, skills, loc, avail);
        if (upd == 1) {
            send_http_response(client, 200, "OK", "{\"message\":\"Volunteer updated\"}");
        } else if (upd == -1) {
            send_http_response(client, 409, "Conflict", "{\"error\":\"Volunteer already exists! Duplicate registration is not allowed.\"}");
        } else {
            send_http_response(client, 404, "Not Found", "{\"error\":\"Volunteer not found\"}");
        }
    }
    else if (strncmp(path, "/api/volunteers/", 16) == 0 && strcmp(method, "DELETE") == 0) {
        int id = atoi(path + 16);
        if (volunteers_delete(id)) send_http_response(client, 200, "OK", "{\"message\":\"Volunteer deleted\"}");
        else send_http_response(client, 404, "Not Found", "{\"error\":\"Volunteer not found\"}");
    }
    /* ---------------- HISTORY (Doubly Linked List) ---------------- */
    else if (strcmp(path, "/api/history") == 0 && strcmp(method, "GET") == 0) {
        char order[32] = "newest";
        get_query_param(query, "order", order, sizeof(order));
        int newest_first = (strcmp(order, "oldest") == 0) ? 0 : 1;
        history_to_json(resp, RESP_BUF_SIZE, newest_first, 0);
        send_http_response(client, 200, "OK", resp);
    }
    else {
        send_http_response(client, 404, "Not Found", "{\"error\":\"Endpoint not found\"}");
    }

    free(req);
    free(resp);
    closesocket(client);
}

int main(void) {
    _mkdir(DATA_DIR);

    /* Load all data from .txt files on startup */
    history_load();
    resources_load();
    requests_load();
    volunteers_load();

    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        printf("WSAStartup failed: %d\n", WSAGetLastError());
        return 1;
    }

    SOCKET server_sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (server_sock == INVALID_SOCKET) {
        printf("Socket creation failed: %d\n", WSAGetLastError());
        WSACleanup();
        return 1;
    }

    int opt = 1;
    setsockopt(server_sock, SOL_SOCKET, SO_REUSEADDR, (const char *)&opt, sizeof(opt));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(PORT);

    if (bind(server_sock, (struct sockaddr *)&addr, sizeof(addr)) == SOCKET_ERROR) {
        printf("Bind failed on port %d: %d\n", PORT, WSAGetLastError());
        closesocket(server_sock);
        WSACleanup();
        return 1;
    }

    if (listen(server_sock, 16) == SOCKET_ERROR) {
        printf("Listen failed: %d\n", WSAGetLastError());
        closesocket(server_sock);
        WSACleanup();
        return 1;
    }

    printf("RescueConnect C Backend running on http://localhost:%d\n", PORT);
    fflush(stdout);

    while (1) {
        SOCKET client = accept(server_sock, NULL, NULL);
        if (client != INVALID_SOCKET) {
            handle_client(client);
        }
    }

    closesocket(server_sock);
    WSACleanup();
    return 0;
}
