#include "webui.h"
#include "notify.h"

#include <arpa/inet.h>
#include <ctype.h>
#include <errno.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static const char g_html_page[] =
"<!DOCTYPE html><html lang='en'><head><meta charset='utf-8'>"
"<meta name='viewport' content='width=device-width,initial-scale=1'>"
"<title>CTR NF 120Hz / 120FPS Homebrew</title>"
"<style>"
":root{--bg:#0b0f1a;--card:#141b2d;--accent:#ff6a00;--accent2:#00d4ff;--ok:#22c55e;--off:#ef4444;--txt:#e5e7eb;--muted:#94a3b8;}"
"*{box-sizing:border-box;font-family:system-ui,-apple-system,Segoe UI,Roboto,sans-serif;}"
"body{margin:0;background:radial-gradient(circle at top,#172038,#0b0f1a 70%);color:var(--txt);min-height:100vh;padding:20px;}"
".wrap{max-width:760px;margin:0 auto;}"
".hdr{display:flex;align-items:center;justify-content:space-between;gap:12px;margin-bottom:18px;}"
".title{font-size:1.5rem;font-weight:800;letter-spacing:.3px;}"
".title span{color:var(--accent);}"
".badge{padding:6px 14px;border-radius:999px;font-weight:700;font-size:.85rem;}"
".on{background:rgba(34,197,94,.18);color:var(--ok);border:1px solid var(--ok);}"
".off{background:rgba(239,68,68,.18);color:var(--off);border:1px solid var(--off);}"
".card{background:var(--card);border:1px solid rgba(255,255,255,.08);border-radius:16px;padding:18px;margin-bottom:14px;box-shadow:0 10px 30px rgba(0,0,0,.35);}"
".hero{display:flex;align-items:center;justify-content:space-between;gap:14px;flex-wrap:wrap;}"
"button{cursor:pointer;border:none;border-radius:12px;padding:12px 20px;font-weight:700;font-size:.95rem;transition:.15s transform,.15s opacity;}"
"button:active{transform:scale(.97);}"
".btn-main{background:linear-gradient(135deg,#ff6a00,#ff9a00);color:#0b0f1a;min-width:190px;}"
".btn-off{background:#293548;color:var(--txt);}"
".btn-danger{background:rgba(239,68,68,.18);color:#fca5a5;border:1px solid rgba(239,68,68,.4);}"
".grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(210px,1fr));gap:10px;}"
".stat{background:rgba(255,255,255,.03);border:1px solid rgba(255,255,255,.06);border-radius:12px;padding:12px;}"
".stat small{display:block;color:var(--muted);font-size:.75rem;text-transform:uppercase;letter-spacing:.6px;}"
".stat b{display:block;margin-top:4px;font-size:1rem;word-break:break-word;}"
".row{display:flex;align-items:center;justify-content:space-between;padding:10px 0;border-bottom:1px solid rgba(255,255,255,.06);gap:12px;}"
".row:last-child{border-bottom:none;}"
"select,input[type=checkbox]{accent-color:var(--accent);}"
"select{background:#0f172a;color:var(--txt);border:1px solid rgba(255,255,255,.16);border-radius:10px;padding:8px 12px;font-weight:600;}"
"input[type=checkbox]{width:20px;height:20px;cursor:pointer;}"
"pre{margin:0;background:#070a12;border:1px solid rgba(255,255,255,.08);border-radius:10px;padding:12px;max-height:200px;overflow:auto;font-size:.78rem;color:#93c5fd;white-space:pre-wrap;}"
".muted{color:var(--muted);font-size:.84rem;}"
"</style></head><body><div class='wrap'>"
"<div class='hdr'><div class='title'>CTR NF <span>120Hz</span> Homebrew <span class='muted'>PS5 14.xx</span></div>"
"<div id='pill' class='badge off'>LOADING</div></div>"
"<div class='card hero'><div><div style='font-size:1.1rem;font-weight:700'>Master Patch Toggle</div>"
"<div class='muted'>Enable or disable live — restores stock bytes when turned OFF.</div></div>"
"<button id='btnToggle' class='btn-main' onclick='toggleMaster()'>Toggle Patch</button></div>"
"<div class='card'><div class='grid'>"
"<div class='stat'><small>Detected Game</small><b id='stGame'>Waiting for CTR NF...</b></div>"
"<div class='stat'><small>Patch Status</small><b id='stPatch'>Idle</b></div>"
"<div class='stat'><small>Display / VideoOut</small><b id='stVideo'>Probing...</b></div>"
"<div class='stat'><small>eboot.bin Base</small><b id='stBase'>-</b></div>"
"</div><div id='stErr' style='margin-top:10px;color:#fca5a5;font-size:.85rem'></div></div>"
"<div class='card'>"
"<div class='row'><div><b>Force 120Hz Output Mode</b><div class='muted'>Negotiate 120Hz via libSceVideoOut (auto 60Hz fallback)</div></div><input type='checkbox' id='opt120hz' onchange='saveOpts()'></div>"
"<div class='row'><div><b>Framerate Target</b><div class='muted'>Requires 120Hz output for >60 FPS</div></div>"
"<select id='optFps' onchange='saveOpts()'><option value='2'>120 FPS Unlocked (FlipRate 0)</option><option value='1'>60 FPS Locked (FlipRate 1 @ 120Hz)</option><option value='0'>30 FPS Stock</option></select></div>"
"<div class='row'><div><b>Disable Motion Blur</b><div class='muted'>Recommended for sharp 120Hz clarity (0x00ef0f52)</div></div><input type='checkbox' id='optBlur' onchange='saveOpts()'></div>"
"<div class='row'><div><b>1080p Performance Mode</b><div class='muted'>Lowers render res to help hold locked 120 FPS (0x017a9db3)</div></div><input type='checkbox' id='opt1080' onchange='saveOpts()'></div>"
"<div class='row'><div><b>PS5 Toast Notifications</b><div class='muted'>Show status popups on toggle & game attach</div></div><input type='checkbox' id='optNotif' onchange='saveOpts()'></div>"
"</div>"
"<div class='card'><div style='display:flex;justify-content:space-between;align-items:center;margin-bottom:8px'>"
"<b>Daemon Log</b><button class='btn-danger' style='padding:7px 12px;font-size:.8rem' onclick='stopDaemon()'>Unload Daemon</button></div>"
"<pre id='logBox'>Connecting...</pre></div>"
"</div>"
"<script>"
"async function refresh(){try{const r=await fetch('/api/status');const d=await r.json();"
"const pill=document.getElementById('pill');pill.textContent=d.enabled?'ENABLED':'DISABLED';"
"pill.className='badge '+(d.enabled?'on':'off');"
"const bt=document.getElementById('btnToggle');bt.textContent=d.enabled?'Disable Patch':'Enable 120Hz Patch';"
"bt.className=d.enabled?'btn-off':'btn-main';"
"document.getElementById('stGame').textContent=d.game_running?(d.title_id+' (PID '+d.pid+')'):'Waiting for CUSA13795 / CUSA14876';"
"document.getElementById('stPatch').textContent=d.patches_applied?'Active ('+d.fps_mode_str+')':(d.enabled?'Armed (Waiting)':'Disabled (Stock)');"
"document.getElementById('stVideo').textContent=d.video_refresh_hz+'Hz — '+d.video_status;"
"document.getElementById('stBase').textContent=d.eboot_base||'—';"
"document.getElementById('stErr').textContent=d.last_error||'';"
"document.getElementById('opt120hz').checked=!!d.force_120hz;"
"document.getElementById('optFps').value=String(d.fps_mode);"
"document.getElementById('optBlur').checked=!!d.disable_motion_blur;"
"document.getElementById('opt1080').checked=!!d.perf_1080p;"
"document.getElementById('optNotif').checked=!!d.notifications;"
"document.getElementById('logBox').textContent=d.log||'(no logs yet)';"
"}catch(e){document.getElementById('stErr').textContent='Connection lost: '+e;}}"
"async function toggleMaster(){await fetch('/api/toggle',{method:'POST'});await refresh();}"
"async function saveOpts(){const body='force_120hz='+(opt120hz.checked?1:0)+'&fps_mode='+optFps.value+'&disable_motion_blur='+(optBlur.checked?1:0)+'&perf_1080p='+(opt1080.checked?1:0)+'&notifications='+(optNotif.checked?1:0);"
"await fetch('/api/config',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body});await refresh();}"
"async function stopDaemon(){if(!confirm('Restore stock bytes and unload daemon?'))return;await fetch('/api/stop',{method:'POST'});document.getElementById('pill').textContent='STOPPED';}"
"refresh();setInterval(refresh,2000);"
"</script></body></html>";

static void json_escape(const char *src, char *dst, size_t dst_size) {
    size_t j = 0;
    for (size_t i = 0; src && src[i] && j + 2 < dst_size; i++) {
        unsigned char c = (unsigned char)src[i];
        if (c == '"' || c == '\\') {
            dst[j++] = '\\';
            dst[j++] = (char)c;
        } else if (c == '\n') {
            dst[j++] = '\\';
            dst[j++] = 'n';
        } else if (c == '\r') {
            continue;
        } else if (c < 0x20) {
            dst[j++] = ' ';
        } else {
            dst[j++] = (char)c;
        }
    }
    dst[j] = '\0';
}

static void send_http_response(int fd, int status_code, const char *status_text,
                               const char *content_type, const char *body) {
    size_t body_len = body ? strlen(body) : 0;
    char hdr[512];
    int hdr_len = snprintf(
        hdr, sizeof(hdr),
        "HTTP/1.1 %d %s\r\n"
        "Content-Type: %s\r\n"
        "Content-Length: %zu\r\n"
        "Access-Control-Allow-Origin: *\r\n"
        "Access-Control-Allow-Methods: GET, POST, OPTIONS\r\n"
        "Connection: close\r\n\r\n",
        status_code, status_text, content_type, body_len);

    if (hdr_len > 0) {
        (void)send(fd, hdr, (size_t)hdr_len, 0);
    }
    if (body_len > 0) {
        (void)send(fd, body, body_len, 0);
    }
}

static bool extract_form_param(const char *body, const char *key, char *val, size_t val_size) {
    if (!body || !key || !val || val_size == 0) {
        return false;
    }
    size_t klen = strlen(key);
    const char *p = body;
    while (*p) {
        if (strncmp(p, key, klen) == 0 && p[klen] == '=') {
            const char *v = p + klen + 1;
            size_t i = 0;
            while (v[i] && v[i] != '&' && i + 1 < val_size) {
                val[i] = v[i];
                i++;
            }
            val[i] = '\0';
            return true;
        }
        const char *amp = strchr(p, '&');
        if (!amp) {
            break;
        }
        p = amp + 1;
    }
    return false;
}

static void build_status_json(ctrnf_app_ctx_t *ctx, char *out, size_t out_size) {
    char log_raw[3072];
    char log_esc[4096];
    char vo_esc[256];
    char err_esc[256];
    char base_str[32];

    log_get_tail(log_raw, sizeof(log_raw));
    json_escape(log_raw, log_esc, sizeof(log_esc));

    pthread_mutex_lock(&ctx->lock);
    json_escape(ctx->video_state.status_text, vo_esc, sizeof(vo_esc));
    json_escape(ctx->patch_state.last_error, err_esc, sizeof(err_esc));
    if (ctx->patch_state.eboot_base != 0) {
        snprintf(base_str, sizeof(base_str), "0x%llx",
                 (unsigned long long)ctx->patch_state.eboot_base);
    } else {
        snprintf(base_str, sizeof(base_str), "");
    }

    snprintf(
        out, out_size,
        "{"
        "\"version\":\"%s\","
        "\"enabled\":%s,"
        "\"force_120hz\":%s,"
        "\"fps_mode\":%d,"
        "\"fps_mode_str\":\"%s\","
        "\"disable_motion_blur\":%s,"
        "\"perf_1080p\":%s,"
        "\"notifications\":%s,"
        "\"game_running\":%s,"
        "\"title_id\":\"%s\","
        "\"pid\":%d,"
        "\"eboot_base\":\"%s\","
        "\"patches_applied\":%s,"
        "\"video_120hz_supported\":%s,"
        "\"video_120hz_active\":%s,"
        "\"video_refresh_hz\":%d,"
        "\"video_status\":\"%s\","
        "\"last_error\":\"%s\","
        "\"log\":\"%s\""
        "}",
        CTRNF120_VERSION,
        ctx->cfg.enabled ? "true" : "false",
        ctx->cfg.force_120hz ? "true" : "false",
        (int)ctx->cfg.fps_mode,
        config_fps_mode_str(ctx->cfg.fps_mode),
        ctx->cfg.disable_motion_blur ? "true" : "false",
        ctx->cfg.perf_1080p ? "true" : "false",
        ctx->cfg.notifications ? "true" : "false",
        (ctx->patch_state.pid > 0) ? "true" : "false",
        ctx->patch_state.title_id,
        (int)ctx->patch_state.pid,
        base_str,
        ctx->patch_state.any_applied ? "true" : "false",
        ctx->video_state.display_supports_120hz ? "true" : "false",
        ctx->video_state.mode_120hz_active ? "true" : "false",
        ctx->video_state.current_refresh_hz,
        vo_esc,
        err_esc,
        log_esc);
    pthread_mutex_unlock(&ctx->lock);
}

static void handle_client(ctrnf_app_ctx_t *ctx, int client_fd) {
    char req[4096];
    ssize_t n = recv(client_fd, req, sizeof(req) - 1, 0);
    if (n <= 0) {
        return;
    }
    req[n] = '\0';

    char method[16] = {0};
    char path[128]  = {0};
    if (sscanf(req, "%15s %127s", method, path) != 2) {
        send_http_response(client_fd, 400, "Bad Request", "text/plain", "Bad Request");
        return;
    }

    if (strcmp(method, "OPTIONS") == 0) {
        send_http_response(client_fd, 204, "No Content", "text/plain", "");
        return;
    }

    const char *body = strstr(req, "\r\n\r\n");
    body = body ? (body + 4) : "";

    if (strcmp(method, "GET") == 0 && (strcmp(path, "/") == 0 || strcmp(path, "/index.html") == 0)) {
        send_http_response(client_fd, 200, "OK", "text/html; charset=utf-8", g_html_page);
        return;
    }

    if (strcmp(method, "GET") == 0 && strcmp(path, "/api/status") == 0) {
        char json[6144];
        build_status_json(ctx, json, sizeof(json));
        send_http_response(client_fd, 200, "OK", "application/json", json);
        return;
    }

    if (strcmp(method, "POST") == 0 &&
        (strcmp(path, "/api/toggle") == 0 ||
         strcmp(path, "/api/enable") == 0 ||
         strcmp(path, "/api/disable") == 0)) {
        bool new_state = false;
        bool notif = true;

        pthread_mutex_lock(&ctx->lock);
        if (strcmp(path, "/api/enable") == 0) {
            ctx->cfg.enabled = true;
        } else if (strcmp(path, "/api/disable") == 0) {
            ctx->cfg.enabled = false;
        } else {
            ctx->cfg.enabled = !ctx->cfg.enabled;
        }
        new_state = ctx->cfg.enabled;
        notif = ctx->cfg.notifications;
        ctx->config_dirty = true;
        config_save(&ctx->cfg, CTRNF120_CONFIG_PATH);
        pthread_mutex_unlock(&ctx->lock);

        ps5_notify(notif, "CTR NF 120Hz Patch: %s", new_state ? "ENABLED" : "DISABLED");

        char json[6144];
        build_status_json(ctx, json, sizeof(json));
        send_http_response(client_fd, 200, "OK", "application/json", json);
        return;
    }

    if (strcmp(method, "POST") == 0 && strcmp(path, "/api/config") == 0) {
        char val[64];
        pthread_mutex_lock(&ctx->lock);
        if (extract_form_param(body, "enabled", val, sizeof(val))) {
            ctx->cfg.enabled = (atoi(val) != 0);
        }
        if (extract_form_param(body, "force_120hz", val, sizeof(val))) {
            ctx->cfg.force_120hz = (atoi(val) != 0);
        }
        if (extract_form_param(body, "fps_mode", val, sizeof(val))) {
            int m = atoi(val);
            if (m >= FPS_MODE_STOCK_30 && m <= FPS_MODE_UNLOCK_120) {
                ctx->cfg.fps_mode = (ctrnf_fps_mode_t)m;
            }
        }
        if (extract_form_param(body, "disable_motion_blur", val, sizeof(val))) {
            ctx->cfg.disable_motion_blur = (atoi(val) != 0);
        }
        if (extract_form_param(body, "perf_1080p", val, sizeof(val))) {
            ctx->cfg.perf_1080p = (atoi(val) != 0);
        }
        if (extract_form_param(body, "notifications", val, sizeof(val))) {
            ctx->cfg.notifications = (atoi(val) != 0);
        }
        if (extract_form_param(body, "custom_title_id", val, sizeof(val))) {
            snprintf(ctx->cfg.custom_title_id, sizeof(ctx->cfg.custom_title_id), "%s", val);
        }
        if (extract_form_param(body, "fps_vaddr_override", val, sizeof(val))) {
            ctx->cfg.fps_vaddr_override = strtoull(val, NULL, 0);
        }
        ctx->config_dirty = true;
        config_save(&ctx->cfg, CTRNF120_CONFIG_PATH);
        pthread_mutex_unlock(&ctx->lock);

        log_msg("Config updated via Web UI");

        char json[6144];
        build_status_json(ctx, json, sizeof(json));
        send_http_response(client_fd, 200, "OK", "application/json", json);
        return;
    }

    if (strcmp(method, "POST") == 0 && strcmp(path, "/api/stop") == 0) {
        pthread_mutex_lock(&ctx->lock);
        ctx->running = false;
        pthread_mutex_unlock(&ctx->lock);
        send_http_response(client_fd, 200, "OK", "application/json", "{\"stopped\":true}");
        return;
    }

    send_http_response(client_fd, 404, "Not Found", "text/plain", "Not Found");
}

static void *webui_thread_main(void *arg) {
    ctrnf_app_ctx_t *ctx = (ctrnf_app_ctx_t *)arg;

    while (ctx->running) {
        struct sockaddr_in cli_addr;
        socklen_t cli_len = sizeof(cli_addr);
        int client_fd = accept(ctx->listen_fd, (struct sockaddr *)&cli_addr, &cli_len);
        if (client_fd < 0) {
            if (!ctx->running) {
                break;
            }
            if (errno == EINTR) {
                continue;
            }
            usleep(50000);
            continue;
        }

        handle_client(ctx, client_fd);
        close(client_fd);
    }

    return NULL;
}

int webui_start(ctrnf_app_ctx_t *ctx, pthread_t *thread_out) {
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        log_msg("ERROR: socket() failed (errno=%d)", errno);
        return -1;
    }

    int opt = 1;
    (void)setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family      = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port        = htons(ctx->cfg.http_port);

    if (bind(fd, (struct sockaddr *)&addr, sizeof(addr)) != 0) {
        log_msg("ERROR: bind(:%u) failed (errno=%d)", (unsigned)ctx->cfg.http_port, errno);
        close(fd);
        return -1;
    }

    if (listen(fd, 8) != 0) {
        log_msg("ERROR: listen() failed (errno=%d)", errno);
        close(fd);
        return -1;
    }

    ctx->listen_fd = fd;
    if (pthread_create(thread_out, NULL, webui_thread_main, ctx) != 0) {
        close(fd);
        ctx->listen_fd = -1;
        return -1;
    }

    log_msg("Homebrew Web UI listening on http://<PS5-IP>:%u", (unsigned)ctx->cfg.http_port);
    return 0;
}

void webui_stop(ctrnf_app_ctx_t *ctx) {
    if (ctx && ctx->listen_fd >= 0) {
        shutdown(ctx->listen_fd, SHUT_RDWR);
        close(ctx->listen_fd);
        ctx->listen_fd = -1;
    }
}

int webui_send_local_command(uint16_t port, const char *endpoint,
                             char *resp_buf, size_t resp_size) {
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        return -1;
    }

    struct timeval tv;
    tv.tv_sec = 2;
    tv.tv_usec = 0;
    (void)setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    (void)setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family      = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port        = htons(port);

    if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) != 0) {
        close(fd);
        return -1;
    }

    char req[256];
    int req_len = snprintf(
        req, sizeof(req),
        "POST %s HTTP/1.1\r\n"
        "Host: 127.0.0.1:%u\r\n"
        "Content-Length: 0\r\n"
        "Connection: close\r\n\r\n",
        endpoint, (unsigned)port);

    if (send(fd, req, (size_t)req_len, 0) < 0) {
        close(fd);
        return -1;
    }

    if (resp_buf && resp_size > 0) {
        ssize_t r = recv(fd, resp_buf, resp_size - 1, 0);
        if (r > 0) {
            resp_buf[r] = '\0';
        } else {
            resp_buf[0] = '\0';
        }
    }

    close(fd);
    return 0;
}
