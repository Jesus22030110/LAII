#include "comun.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

#define PUERTO 8765
#define MAX_CUERPO 200000

static int enviar_todo(int fd, const char *p, size_t n) {
    size_t off = 0;
    while (off < n) {
        ssize_t w = write(fd, p + off, n - off);
        if (w <= 0) return 0;
        off += (size_t)w;
    }
    return 1;
}

static void responder(int fd, int status, const char *tipo, const char *cuerpo, size_t n) {
    char head[256];
    const char *txt = status == 200 ? "OK" : "Error";
    int h = snprintf(head, sizeof head,
                     "HTTP/1.1 %d %s\r\nContent-Type: %s\r\nContent-Length: %zu\r\n"
                     "Connection: close\r\nCache-Control: no-store\r\n\r\n",
                     status, txt, tipo, n);
    if (h > 0) enviar_todo(fd, head, (size_t)h);
    if (cuerpo && n) enviar_todo(fd, cuerpo, n);
}

static void json_escape(Buf *b, const char *s) {
    buf_add(b, "\"");
    for (; s && *s; s++) {
        unsigned char c = (unsigned char)*s;
        if (c == '"' || c == '\\') buf_fmt(b, "\\%c", c);
        else if (c == '\n') buf_add(b, "\\n");
        else if (c == '\r') buf_add(b, "\\r");
        else if (c == '\t') buf_add(b, "\\t");
        else if (c < 0x20) buf_fmt(b, "\\u%04x", c);
        else buf_addn(b, (char *)s, 1);
    }
    buf_add(b, "\"");
}

static int hex4(const char *p) {
    int v = 0;
    for (int i = 0; i < 4; i++) {
        char c = p[i];
        int d;
        if (c >= '0' && c <= '9') d = c - '0';
        else if (c >= 'a' && c <= 'f') d = c - 'a' + 10;
        else if (c >= 'A' && c <= 'F') d = c - 'A' + 10;
        else return -1;
        v = (v << 4) | d;
    }
    return v;
}

static void utf8(Buf *b, unsigned cp) {
    if (cp < 0x80) {
        char c = (char)cp;
        buf_addn(b, &c, 1);
    } else if (cp < 0x800) {
        char s[2] = {(char)(0xC0 | (cp >> 6)), (char)(0x80 | (cp & 0x3F))};
        buf_addn(b, s, 2);
    } else {
        char s[3] = {(char)(0xE0 | (cp >> 12)), (char)(0x80 | ((cp >> 6) & 0x3F)),
                     (char)(0x80 | (cp & 0x3F))};
        buf_addn(b, s, 3);
    }
}

static char *json_fuente(const char *body) {
    const char *p = strstr(body, "\"fuente\"");
    if (!p) return NULL;
    p = strchr(p, ':');
    if (!p) return NULL;
    p++;
    while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
    if (*p != '"') return NULL;
    p++;
    Buf b;
    buf_init(&b);
    while (*p && *p != '"') {
        if (*p == '\\') {
            p++;
            if (*p == 'n') buf_add(&b, "\n");
            else if (*p == 'r') buf_add(&b, "\r");
            else if (*p == 't') buf_add(&b, "\t");
            else if (*p == 'u') {
                int cp = hex4(p + 1);
                if (cp < 0) break;
                utf8(&b, (unsigned)cp);
                p += 4;
            } else if (*p) {
                buf_addn(&b, p, 1);
            }
            if (*p) p++;
            continue;
        }
        buf_addn(&b, p, 1);
        p++;
    }
    char *s = malloc(b.n + 1);
    memcpy(s, b.data, b.n + 1);
    buf_free(&b);
    return s;
}

static void servir_archivo(int fd, const char *ruta, const char *tipo) {
    struct stat st;
    char *datos = leer_archivo(ruta);
    if (!datos || stat(ruta, &st) != 0) {
        responder(fd, 404, "text/plain", "no", 2);
        free(datos);
    } else {
        responder(fd, 200, tipo, datos, (size_t)st.st_size);
        free(datos);
    }
}
static int nombre_ejemplo(const char *nombre) {
    if (!nombre || strstr(nombre, "..") || strchr(nombre, '/') || strchr(nombre, '\\')) return 0;
    size_t n = strlen(nombre);
    return n > 7 && strcmp(nombre + n - 7, ".canvas") == 0;
}

static void atender(int fd) {
    Buf req;
    buf_init(&req);
    char tmp[4096];
    while (!strstr(req.data, "\r\n\r\n") && req.n < 65536) {
        ssize_t n = read(fd, tmp, sizeof tmp);
        if (n <= 0) break;
        buf_addn(&req, tmp, (size_t)n);
    }
    char *sep = strstr(req.data, "\r\n\r\n");
    char metodo[8] = {0};
    char ruta[256] = {0};
    sscanf(req.data, "%7s %255s", metodo, ruta);
    char *consulta = strchr(ruta, '?');
    if (consulta) *consulta = 0;
    long largo = 0;
    char *cl = strstr(req.data, "Content-Length:");
    if (!cl) cl = strstr(req.data, "content-length:");
    if (cl) largo = strtol(cl + 15, NULL, 10);
    Buf cuerpo;
    buf_init(&cuerpo);
    if (sep) buf_add(&cuerpo, sep + 4);
    if (largo < 0) largo = 0;
    if (largo > MAX_CUERPO) {
        const char *msg = "{\"ok\":false,\"errores\":[\"el programa es demasiado largo\"]}";
        responder(fd, 400, "application/json; charset=utf-8", msg, strlen(msg));
        buf_free(&req);
        buf_free(&cuerpo);
        return;
    }
    while ((long)cuerpo.n < largo) {
        ssize_t n = read(fd, tmp, sizeof tmp);
        if (n <= 0) break;
        buf_addn(&cuerpo, tmp, (size_t)n);
    }
    if (strcmp(metodo, "GET") == 0 && strcmp(ruta, "/documentacion_final_LYAII.pdf") == 0) {
        servir_archivo(fd, "web/documentacion_final_LYAII.pdf", "application/pdf");
    } else if (strcmp(metodo, "GET") == 0 && strcmp(ruta, "/ayuda.pdf") == 0) {
        servir_archivo(fd, "web/ayuda.pdf", "application/pdf");
    } else if (strcmp(metodo, "GET") == 0 && strcmp(ruta, "/equipo.jpg") == 0) {
        servir_archivo(fd, "web/equipo.jpg", "image/jpeg");
    } else if (strcmp(metodo, "GET") == 0 && (strcmp(ruta, "/") == 0 || strcmp(ruta, "/index.html") == 0)) {
        char *html = leer_archivo("web/index.html");
        if (!html) responder(fd, 404, "text/plain", "no esta web/index.html", 21);
        else {
            responder(fd, 200, "text/html; charset=utf-8", html, strlen(html));
            free(html);
        }
    } else if (strcmp(metodo, "GET") == 0 && strcmp(ruta, "/ejemplos") == 0) {
        const char *js =
            "[{\"archivo\":\"mosaico.canvas\",\"titulo\":\"Escena\"},"
            "{\"archivo\":\"orbita.canvas\",\"titulo\":\"Acciones\"},"
            "{\"archivo\":\"mandala.canvas\",\"titulo\":\"Decision\"},"
            "{\"archivo\":\"con_errores.canvas\",\"titulo\":\"Con errores\"}]";
        responder(fd, 200, "application/json; charset=utf-8", js, strlen(js));
    } else if (strcmp(metodo, "GET") == 0 && strncmp(ruta, "/ejemplo/", 9) == 0) {
        const char *nombre = ruta + 9;
        if (!nombre_ejemplo(nombre)) responder(fd, 404, "text/plain", "no", 2);
        else {
            char path[320];
            snprintf(path, sizeof path, "ejemplos/%s", nombre);
            char *txt = leer_archivo(path);
            if (!txt) responder(fd, 404, "text/plain", "no", 2);
            else {
                responder(fd, 200, "text/plain; charset=utf-8", txt, strlen(txt));
                free(txt);
            }
        }
    } else if (strcmp(metodo, "POST") == 0 && strcmp(ruta, "/compilar") == 0) {
        char *fuente = json_fuente(cuerpo.data);
        Resultado r;
        compilar(fuente ? fuente : "", &r);
        Buf out;
        buf_init(&out);
        buf_fmt(&out, "{\"ok\":%s,\"errores\":[", r.ok ? "true" : "false");
        for (int i = 0; i < r.errores.n; i++) {
            if (i) buf_add(&out, ",");
            char linea[480];
            snprintf(linea, sizeof linea, "[%s] línea %d, columna %d%s%s%s: %s",
                     r.errores.v[i].fase, r.errores.v[i].linea, r.errores.v[i].columna,
                     r.errores.v[i].token[0] ? ", token '" : "",
                     r.errores.v[i].token,
                     r.errores.v[i].token[0] ? "'" : "",
                     r.errores.v[i].mensaje);
            json_escape(&out, linea);
        }
        buf_add(&out, "],\"tokens\":");
        json_escape(&out, r.texto_tokens.data);
        buf_add(&out, ",\"ast\":");
        json_escape(&out, r.texto_ast.data);
        buf_add(&out, ",\"simbolos\":");
        json_escape(&out, r.texto_simbolos.data);
        buf_add(&out, ",\"posfijo\":");
        json_escape(&out, r.texto_posfijo.data);
        buf_add(&out, ",\"html\":");
        if (r.ok) json_escape(&out, r.html.data);
        else buf_add(&out, "null");
        buf_add(&out, "}");
        responder(fd, 200, "application/json; charset=utf-8", out.data, out.n);
        buf_free(&out);
        resultado_free(&r);
        free(fuente);
    } else {
        responder(fd, 404, "text/plain", "no", 2);
    }
    buf_free(&req);
    buf_free(&cuerpo);
}

int servir(void) {
    signal(SIGPIPE, SIG_IGN);
    int s = socket(AF_INET, SOCK_STREAM, 0);
    if (s < 0) {
        perror("socket");
        return 1;
    }
    int yes = 1;
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes);
    struct sockaddr_in dir;
    memset(&dir, 0, sizeof dir);
    dir.sin_family = AF_INET;
    dir.sin_port = htons(PUERTO);
    /* 0.0.0.0: el puerto que publica Docker no entra si solo se escucha en 127.0.0.1. */
    dir.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(s, (struct sockaddr *)&dir, sizeof dir) != 0) {
        perror("bind");
        close(s);
        return 1;
    }
    if (listen(s, 8) != 0) {
        perror("listen");
        close(s);
        return 1;
    }
    printf("CanvasScript en http://127.0.0.1:%d\n", PUERTO);
    fflush(stdout);
    for (;;) {
        int c = accept(s, NULL, NULL);
        if (c < 0) continue;
        atender(c);
        close(c);
    }
}
