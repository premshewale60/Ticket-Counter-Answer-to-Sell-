/*
 * Game 8: Ticket Counter (Answer to Sell) - Local Web Server
 * ==========================================================
 * Uses Winsock2 (HTTP/1.1 on 127.0.0.1:8080) to serve the interactive UI
 * (index.html) and expose REST JSON endpoints backed by:
 *   1. Singly Linked List Queue (FIFO) for Customers
 *   2. Array-based Question Bank for DSA Questions
 */

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <winsock2.h>
#include <ws2tcpip.h>

#define DEFAULT_PORT 8080
#define MAX_QUESTIONS 50
#define MAX_TEXT_LEN 160
#define MAX_OPT_LEN 64
#define MAX_NAME_LEN 40
#define NUM_OPTIONS 3
#define MAX_ANGER 100
#define INITIAL_LIVES 3
#define WRONG_ANSWER_ANGER 35
#define ANGER_PER_SECOND 4

/* =========================================================================
 * DATA STRUCTURES (Linked-List Queue + Array Question Bank + Game State)
 * ========================================================================= */

typedef struct {
    int id;
    char text[MAX_TEXT_LEN];
    char options[NUM_OPTIONS][MAX_OPT_LEN];
    int correctIndex;
    char topic[32];
} Question;

typedef struct {
    Question items[MAX_QUESTIONS];
    int count;
    int nextId;
} QuestionBank;

typedef struct CustomerNode {
    int id;
    char name[MAX_NAME_LEN];
    int anger;
    struct CustomerNode *next;
} CustomerNode;

typedef struct {
    CustomerNode *front;
    CustomerNode *rear;
    int size;
    int nextId;
} CustomerQueue;

typedef enum {
    GAME_IDLE = 0,
    GAME_PLAYING = 1,
    GAME_WON = 2,
    GAME_OVER = 3
} GameStatus;

typedef struct {
    GameStatus status;
    int lives;
    int score;
    int ticketsSold;
    int angryLeft;
    int roundNum;
    int currentQuestionId;
    time_t gameStart;
    time_t lastTick;
    char lastEvent[192];
} GameState;

static CustomerQueue g_queue;
static QuestionBank g_qbank;
static GameState g_game;

/* =========================================================================
 * LINKED-LIST QUEUE OPERATIONS (FIFO)
 * ========================================================================= */

static void initQueue(CustomerQueue *q) {
    q->front = NULL;
    q->rear = NULL;
    q->size = 0;
    q->nextId = 1;
}

static int isQueueEmpty(const CustomerQueue *q) {
    return q->front == NULL;
}

static CustomerNode *enqueueCustomer(CustomerQueue *q, const char *name, int initialAnger) {
    CustomerNode *node = (CustomerNode *)malloc(sizeof(CustomerNode));
    if (!node) return NULL;
    node->id = q->nextId++;
    snprintf(node->name, sizeof(node->name), "%s", name);
    if (initialAnger < 0) initialAnger = 0;
    if (initialAnger > MAX_ANGER) initialAnger = MAX_ANGER;
    node->anger = initialAnger;
    node->next = NULL;

    if (q->rear == NULL) {
        q->front = node;
        q->rear = node;
    } else {
        q->rear->next = node;
        q->rear = node;
    }
    q->size++;
    return node;
}

static int dequeueCustomer(CustomerQueue *q, CustomerNode *outCopy) {
    if (isQueueEmpty(q)) return 0;
    CustomerNode *temp = q->front;
    if (outCopy) {
        *outCopy = *temp;
        outCopy->next = NULL;
    }
    q->front = temp->next;
    if (q->front == NULL) {
        q->rear = NULL;
    }
    free(temp);
    q->size--;
    return 1;
}

static CustomerNode *findCustomerById(const CustomerQueue *q, int id) {
    CustomerNode *curr = q->front;
    while (curr != NULL) {
        if (curr->id == id) return curr;
        curr = curr->next;
    }
    return NULL;
}

static int updateCustomer(CustomerQueue *q, int id, const char *newName, int newAnger) {
    CustomerNode *node = findCustomerById(q, id);
    if (!node) return 0;
    if (newName && newName[0] != '\0') {
        snprintf(node->name, sizeof(node->name), "%s", newName);
    }
    if (newAnger >= 0) {
        node->anger = newAnger > MAX_ANGER ? MAX_ANGER : newAnger;
    }
    return 1;
}

static void clearQueue(CustomerQueue *q) {
    CustomerNode dummy;
    while (dequeueCustomer(q, &dummy)) {
    }
}

static void enqueueSampleCustomers(CustomerQueue *q, int count) {
    static const char *names[] = {
        "Aarav", "Diya", "Kabir", "Meera", "Rohan",
        "Ananya", "Vikram", "Sanya", "Ishaan", "Neha",
        "Arjun", "Pooja", "Rahul", "Tara", "Dev"
    };
    int pool = (int)(sizeof(names) / sizeof(names[0]));
    for (int i = 0; i < count; i++) {
        enqueueCustomer(q, names[i % pool], 0);
    }
}

/* =========================================================================
 * ARRAY QUESTION BANK OPERATIONS
 * ========================================================================= */

static void initQuestionBank(QuestionBank *qb) {
    qb->count = 0;
    qb->nextId = 1;
}

static int createQuestion(QuestionBank *qb, const char *topic, const char *text,
                          const char *opt0, const char *opt1, const char *opt2,
                          int correctIndex) {
    if (qb->count >= MAX_QUESTIONS) return -1;
    if (correctIndex < 0 || correctIndex >= NUM_OPTIONS) return -1;
    Question *q = &qb->items[qb->count];
    q->id = qb->nextId++;
    snprintf(q->topic, sizeof(q->topic), "%s", topic);
    snprintf(q->text, sizeof(q->text), "%s", text);
    snprintf(q->options[0], sizeof(q->options[0]), "%s", opt0);
    snprintf(q->options[1], sizeof(q->options[1]), "%s", opt1);
    snprintf(q->options[2], sizeof(q->options[2]), "%s", opt2);
    q->correctIndex = correctIndex;
    qb->count++;
    return q->id;
}

static void loadDefaultQuestions(QuestionBank *qb) {
    initQuestionBank(qb);
    createQuestion(qb, "Queue", "Which data structure follows the FIFO principle?",
                   "Stack", "Queue", "Tree", 1);
    createQuestion(qb, "Stack", "Which data structure follows the LIFO principle?",
                   "Stack", "Queue", "Graph", 0);
    createQuestion(qb, "Queue", "In a Queue, where are new elements inserted?",
                   "Front", "Middle", "Rear", 2);
    createQuestion(qb, "Queue", "Removing an element from the front of a queue is called?",
                   "Push", "Dequeue", "Peek", 1);
    createQuestion(qb, "Array", "What is the time complexity to access an array element by index?",
                   "O(1)", "O(n)", "O(log n)", 0);
    createQuestion(qb, "Linked List", "Which pointer in a singly linked list queue tracks the newest node?",
                   "Head", "Top", "Rear", 2);
    createQuestion(qb, "Stack", "Which operation inspects the top of a stack without removing it?",
                   "Pop", "Peek", "Enqueue", 1);
    createQuestion(qb, "Sorting", "Which algorithm repeatedly divides a sorted array in half to search?",
                   "Linear Search", "Bubble Sort", "Binary Search", 2);
    createQuestion(qb, "Array", "Deleting from the start of a contiguous array takes what time?",
                   "O(1)", "O(n)", "O(log n)", 1);
    createQuestion(qb, "Stack", "Undo functionality in editors is typically implemented using a?",
                   "Stack", "Queue", "Heap", 0);
}

static int findQuestionIndexById(const QuestionBank *qb, int id) {
    for (int i = 0; i < qb->count; i++) {
        if (qb->items[i].id == id) return i;
    }
    return -1;
}

static int updateQuestion(QuestionBank *qb, int id, const char *topic, const char *text,
                          const char *opt0, const char *opt1, const char *opt2,
                          int correctIndex) {
    int idx = findQuestionIndexById(qb, id);
    if (idx == -1 || correctIndex < 0 || correctIndex >= NUM_OPTIONS) return 0;
    Question *q = &qb->items[idx];
    if (topic && topic[0]) snprintf(q->topic, sizeof(q->topic), "%s", topic);
    if (text && text[0]) snprintf(q->text, sizeof(q->text), "%s", text);
    if (opt0 && opt0[0]) snprintf(q->options[0], sizeof(q->options[0]), "%s", opt0);
    if (opt1 && opt1[0]) snprintf(q->options[1], sizeof(q->options[1]), "%s", opt1);
    if (opt2 && opt2[0]) snprintf(q->options[2], sizeof(q->options[2]), "%s", opt2);
    q->correctIndex = correctIndex;
    return 1;
}

static int deleteQuestion(QuestionBank *qb, int id) {
    int idx = findQuestionIndexById(qb, id);
    if (idx == -1) return 0;
    for (int i = idx; i < qb->count - 1; i++) {
        qb->items[i] = qb->items[i + 1];
    }
    qb->count--;
    return 1;
}

/* =========================================================================
 * GAME ENGINE LOGIC
 * ========================================================================= */

static void pickNextQuestionForFront(void) {
    if (g_qbank.count == 0) {
        g_game.currentQuestionId = -1;
        return;
    }
    int idx = rand() % g_qbank.count;
    g_game.currentQuestionId = g_qbank.items[idx].id;
    g_game.lastTick = time(NULL);
}

static void initGame(void) {
    g_game.status = GAME_IDLE;
    g_game.lives = INITIAL_LIVES;
    g_game.score = 0;
    g_game.ticketsSold = 0;
    g_game.angryLeft = 0;
    g_game.roundNum = 1;
    g_game.currentQuestionId = -1;
    g_game.gameStart = time(NULL);
    g_game.lastTick = g_game.gameStart;
    snprintf(g_game.lastEvent, sizeof(g_game.lastEvent),
             "Ready! Enqueue customers or click Start Game.");
}

static void startGame(int waveSize, int keepCurrentQueue) {
    if (g_qbank.count == 0) {
        loadDefaultQuestions(&g_qbank);
    }
    if (!keepCurrentQueue || isQueueEmpty(&g_queue)) {
        clearQueue(&g_queue);
        if (waveSize < 1) waveSize = 5;
        if (waveSize > 15) waveSize = 15;
        enqueueSampleCustomers(&g_queue, waveSize);
    }
    g_game.status = GAME_PLAYING;
    g_game.lives = INITIAL_LIVES;
    g_game.score = 0;
    g_game.ticketsSold = 0;
    g_game.angryLeft = 0;
    g_game.roundNum = 1;
    g_game.gameStart = time(NULL);
    pickNextQuestionForFront();
    snprintf(g_game.lastEvent, sizeof(g_game.lastEvent),
             "Ticket counter opened! %d customer(s) in queue.", g_queue.size);
}

static void handleAngryDeparture(void) {
    CustomerNode removed;
    if (dequeueCustomer(&g_queue, &removed)) {
        g_game.lives--;
        g_game.angryLeft++;
        if (g_game.lives <= 0) {
            g_game.lives = 0;
            g_game.status = GAME_OVER;
            g_game.currentQuestionId = -1;
            snprintf(g_game.lastEvent, sizeof(g_game.lastEvent),
                     "%s left angry (100%%)! Out of lives — GAME OVER.", removed.name);
        } else if (isQueueEmpty(&g_queue)) {
            g_game.status = GAME_WON;
            g_game.currentQuestionId = -1;
            snprintf(g_game.lastEvent, sizeof(g_game.lastEvent),
                     "%s left angry, but queue is cleared! Round complete.", removed.name);
        } else {
            g_game.roundNum++;
            pickNextQuestionForFront();
            snprintf(g_game.lastEvent, sizeof(g_game.lastEvent),
                     "%s reached 100%% anger and left (DEQUEUED)! Lost 1 life.", removed.name);
        }
    }
}

static void tickGameAnger(void) {
    if (g_game.status != GAME_PLAYING || isQueueEmpty(&g_queue)) return;
    time_t now = time(NULL);
    int elapsed = (int)difftime(now, g_game.lastTick);
    if (elapsed <= 0) return;
    g_game.lastTick = now;

    CustomerNode *front = g_queue.front;
    front->anger += elapsed * ANGER_PER_SECOND;
    if (front->anger >= MAX_ANGER) {
        front->anger = MAX_ANGER;
        handleAngryDeparture();
    }
}

static void submitGameAnswer(int optionIndex) {
    if (g_game.status != GAME_PLAYING || isQueueEmpty(&g_queue)) return;
    tickGameAnger();
    if (g_game.status != GAME_PLAYING || isQueueEmpty(&g_queue)) return;

    int qIdx = findQuestionIndexById(&g_qbank, g_game.currentQuestionId);
    if (qIdx == -1) {
        pickNextQuestionForFront();
        qIdx = findQuestionIndexById(&g_qbank, g_game.currentQuestionId);
        if (qIdx == -1) return;
    }

    const Question *q = &g_qbank.items[qIdx];
    CustomerNode *front = g_queue.front;

    if (optionIndex == q->correctIndex) {
        int bonus = front->anger <= 25 ? 10 : 0;
        int pts = 20 + bonus;
        g_game.score += pts;
        g_game.ticketsSold++;
        CustomerNode served;
        dequeueCustomer(&g_queue, &served);
        if (isQueueEmpty(&g_queue)) {
            g_game.status = GAME_WON;
            g_game.currentQuestionId = -1;
            snprintf(g_game.lastEvent, sizeof(g_game.lastEvent),
                     "Correct! %s bought a ticket (+%d pts). All customers served — YOU WIN!",
                     served.name, pts);
        } else {
            g_game.roundNum++;
            pickNextQuestionForFront();
            snprintf(g_game.lastEvent, sizeof(g_game.lastEvent),
                     "Correct! %s bought a ticket and was DEQUEUED (+%d pts).",
                     served.name, pts);
        }
    } else {
        front->anger += WRONG_ANSWER_ANGER;
        if (front->anger >= MAX_ANGER) {
            front->anger = MAX_ANGER;
            handleAngryDeparture();
        } else {
            snprintf(g_game.lastEvent, sizeof(g_game.lastEvent),
                     "Wrong answer! %s's anger jumped +%d%% (now %d%%).",
                     front->name, WRONG_ANSWER_ANGER, front->anger);
        }
    }
}

/* =========================================================================
 * JSON & HTTP UTILITIES
 * ========================================================================= */

static void jsonEscape(const char *src, char *dst, size_t dstSize) {
    size_t j = 0;
    for (size_t i = 0; src[i] != '\0' && j + 2 < dstSize; i++) {
        unsigned char c = (unsigned char)src[i];
        if (c == '"' || c == '\\') {
            if (j + 3 >= dstSize) break;
            dst[j++] = '\\';
            dst[j++] = (char)c;
        } else if (c == '\n') {
            if (j + 3 >= dstSize) break;
            dst[j++] = '\\';
            dst[j++] = 'n';
        } else if (c == '\r') {
            continue;
        } else if (c < 32) {
            dst[j++] = ' ';
        } else {
            dst[j++] = (char)c;
        }
    }
    dst[j] = '\0';
}

/* Simple JSON field extractors for flat request objects */
static int extractJsonString(const char *json, const char *key, char *out, size_t outSize) {
    char pattern[64];
    snprintf(pattern, sizeof(pattern), "\"%s\"", key);
    const char *p = strstr(json, pattern);
    if (!p) return 0;
    p += strlen(pattern);
    while (*p && (*p == ' ' || *p == '\t' || *p == ':')) p++;
    if (*p != '"') return 0;
    p++;
    size_t i = 0;
    while (*p && *p != '"' && i + 1 < outSize) {
        if (*p == '\\' && *(p + 1) != '\0') {
            p++;
        }
        out[i++] = *p++;
    }
    out[i] = '\0';
    return 1;
}

static int extractJsonInt(const char *json, const char *key, int *outVal) {
    char pattern[64];
    snprintf(pattern, sizeof(pattern), "\"%s\"", key);
    const char *p = strstr(json, pattern);
    if (!p) return 0;
    p += strlen(pattern);
    while (*p && (*p == ' ' || *p == '\t' || *p == ':')) p++;
    if (*p == '\0') return 0;
    char *endPtr = NULL;
    long v = strtol(p, &endPtr, 10);
    if (endPtr == p) return 0;
    *outVal = (int)v;
    return 1;
}

static int extractQueryInt(const char *path, const char *key, int *outVal) {
    const char *q = strchr(path, '?');
    if (!q) return 0;
    char pattern[64];
    snprintf(pattern, sizeof(pattern), "%s=", key);
    const char *p = strstr(q, pattern);
    if (!p) return 0;
    p += strlen(pattern);
    char *endPtr = NULL;
    long v = strtol(p, &endPtr, 10);
    if (endPtr == p) return 0;
    *outVal = (int)v;
    return 1;
}

static int extractQueryStr(const char *path, const char *key, char *out, size_t outSize) {
    const char *q = strchr(path, '?');
    if (!q) return 0;
    char pattern[64];
    snprintf(pattern, sizeof(pattern), "%s=", key);
    const char *p = strstr(q, pattern);
    if (!p) return 0;
    p += strlen(pattern);
    size_t i = 0;
    while (*p && *p != '&' && i + 1 < outSize) {
        out[i++] = *p++;
    }
    out[i] = '\0';
    return 1;
}

static void buildStateJson(char *buf, size_t bufSize) {
    size_t off = 0;
    const char *statusStr = "idle";
    if (g_game.status == GAME_PLAYING) statusStr = "playing";
    else if (g_game.status == GAME_WON) statusStr = "won";
    else if (g_game.status == GAME_OVER) statusStr = "over";

    int elapsedSec = (g_game.status == GAME_PLAYING)
                         ? (int)difftime(time(NULL), g_game.gameStart)
                         : 0;
    char escEvent[384];
    jsonEscape(g_game.lastEvent, escEvent, sizeof(escEvent));

    off += (size_t)snprintf(
        buf + off, bufSize - off,
        "{\"game\":{\"status\":\"%s\",\"lives\":%d,\"maxLives\":%d,"
        "\"score\":%d,\"ticketsSold\":%d,\"angryLeft\":%d,"
        "\"round\":%d,\"elapsedSec\":%d,\"currentQuestionId\":%d,\"lastEvent\":\"%s\"},",
        statusStr, g_game.lives, INITIAL_LIVES,
        g_game.score, g_game.ticketsSold, g_game.angryLeft,
        g_game.roundNum, elapsedSec, g_game.currentQuestionId, escEvent);

    /* Queue nodes (Linked List FIFO) */
    off += (size_t)snprintf(buf + off, bufSize - off, "\"queue\":{\"size\":%d,\"items\":[",
                            g_queue.size);
    CustomerNode *curr = g_queue.front;
    int pos = 1;
    while (curr && off + 256 < bufSize) {
        char escName[128];
        jsonEscape(curr->name, escName, sizeof(escName));
        const char *role = "IN_LINE";
        if (curr == g_queue.front && curr == g_queue.rear) role = "FRONT_REAR";
        else if (curr == g_queue.front) role = "FRONT";
        else if (curr == g_queue.rear) role = "REAR";

        off += (size_t)snprintf(
            buf + off, bufSize - off,
            "%s{\"id\":%d,\"name\":\"%s\",\"anger\":%d,\"pos\":%d,\"role\":\"%s\"}",
            (pos > 1 ? "," : ""), curr->id, escName, curr->anger, pos, role);
        curr = curr->next;
        pos++;
    }

    /* Question Bank (Array) */
    off += (size_t)snprintf(buf + off, bufSize - off,
                            "]},\"questionBank\":{\"count\":%d,\"capacity\":%d,\"items\":[",
                            g_qbank.count, MAX_QUESTIONS);
    for (int i = 0; i < g_qbank.count && off + 512 < bufSize; i++) {
        const Question *q = &g_qbank.items[i];
        char eTopic[80], eText[340], e0[140], e1[140], e2[140];
        jsonEscape(q->topic, eTopic, sizeof(eTopic));
        jsonEscape(q->text, eText, sizeof(eText));
        jsonEscape(q->options[0], e0, sizeof(e0));
        jsonEscape(q->options[1], e1, sizeof(e1));
        jsonEscape(q->options[2], e2, sizeof(e2));

        off += (size_t)snprintf(
            buf + off, bufSize - off,
            "%s{\"index\":%d,\"id\":%d,\"topic\":\"%s\",\"text\":\"%s\","
            "\"options\":[\"%s\",\"%s\",\"%s\"],\"correctIndex\":%d}",
            (i > 0 ? "," : ""), i, q->id, eTopic, eText, e0, e1, e2, q->correctIndex);
    }

    snprintf(buf + off, bufSize - off, "]}}");
}

static void sendHttpResponse(SOCKET client, int statusCode, const char *statusText,
                             const char *contentType, const char *body, size_t bodyLen) {
    char header[512];
    int hLen = snprintf(
        header, sizeof(header),
        "HTTP/1.1 %d %s\r\n"
        "Content-Type: %s\r\n"
        "Content-Length: %zu\r\n"
        "Cache-Control: no-store\r\n"
        "Connection: close\r\n\r\n",
        statusCode, statusText, contentType, bodyLen);
    send(client, header, hLen, 0);
    if (body && bodyLen > 0) {
        size_t sent = 0;
        while (sent < bodyLen) {
            int n = send(client, body + sent, (int)(bodyLen - sent), 0);
            if (n <= 0) break;
            sent += (size_t)n;
        }
    }
}

static void sendJsonResponse(SOCKET client, int statusCode, const char *json) {
    const char *statusText = (statusCode == 200) ? "OK" :
                             (statusCode == 400) ? "Bad Request" :
                             (statusCode == 404) ? "Not Found" : "Error";
    sendHttpResponse(client, statusCode, statusText, "application/json; charset=utf-8",
                     json, strlen(json));
}

static void serveHtmlFile(SOCKET client, const char *filename) {
    FILE *fp = fopen(filename, "rb");
    if (!fp) {
        const char *msg = "<h1>index.html not found</h1>";
        sendHttpResponse(client, 404, "Not Found", "text/html; charset=utf-8",
                         msg, strlen(msg));
        return;
    }
    fseek(fp, 0, SEEK_END);
    long fsize = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    if (fsize < 0) {
        fclose(fp);
        return;
    }
    char *content = (char *)malloc((size_t)fsize + 1);
    if (!content) {
        fclose(fp);
        return;
    }
    size_t readLen = fread(content, 1, (size_t)fsize, fp);
    fclose(fp);
    content[readLen] = '\0';
    sendHttpResponse(client, 200, "OK", "text/html; charset=utf-8", content, readLen);
    free(content);
}

static void handleRequest(SOCKET client) {
    char reqBuf[16384];
    int total = 0;
    int headerEnd = -1;
    int contentLength = 0;

    while (total < (int)sizeof(reqBuf) - 1) {
        int n = recv(client, reqBuf + total, (int)sizeof(reqBuf) - 1 - total, 0);
        if (n <= 0) break;
        total += n;
        reqBuf[total] = '\0';

        if (headerEnd == -1) {
            char *hdrEndPtr = strstr(reqBuf, "\r\n\r\n");
            if (hdrEndPtr) {
                headerEnd = (int)(hdrEndPtr - reqBuf) + 4;
                const char *cl = strstr(reqBuf, "Content-Length:");
                if (!cl) cl = strstr(reqBuf, "content-length:");
                if (cl && cl < hdrEndPtr) {
                    contentLength = atoi(cl + 15);
                }
            }
        }
        if (headerEnd != -1 && (total - headerEnd) >= contentLength) {
            break;
        }
    }

    if (total <= 0) return;

    char method[16] = {0};
    char fullPath[512] = {0};
    if (sscanf(reqBuf, "%15s %511s", method, fullPath) != 2) {
        sendJsonResponse(client, 400, "{\"error\":\"Malformed HTTP request\"}");
        return;
    }

    char path[512] = {0};
    const char *qMark = strchr(fullPath, '?');
    if (qMark) {
        size_t len = (size_t)(qMark - fullPath);
        if (len >= sizeof(path)) len = sizeof(path) - 1;
        memcpy(path, fullPath, len);
        path[len] = '\0';
    } else {
        snprintf(path, sizeof(path), "%s", fullPath);
    }

    const char *body = (headerEnd != -1) ? (reqBuf + headerEnd) : "";

    /* Static UI */
    if (strcmp(method, "GET") == 0 &&
        (strcmp(path, "/") == 0 || strcmp(path, "/index.html") == 0)) {
        serveHtmlFile(client, "index.html");
        return;
    }

    char *stateJson = (char *)malloc(65536);
    if (!stateJson) {
        sendJsonResponse(client, 500, "{\"error\":\"Out of memory\"}");
        return;
    }

    /* API Routes */
    if (strcmp(method, "GET") == 0 && strcmp(path, "/api/state") == 0) {
        buildStateJson(stateJson, 65536);
        sendJsonResponse(client, 200, stateJson);
    } else if (strcmp(method, "POST") == 0 && strcmp(path, "/api/queue") == 0) {
        char name[MAX_NAME_LEN] = "Guest";
        int anger = 0;
        extractJsonString(body, "name", name, sizeof(name));
        extractJsonInt(body, "anger", &anger);
        if (name[0] == '\0') snprintf(name, sizeof(name), "Guest");
        CustomerNode *added = enqueueCustomer(&g_queue, name, anger);
        if (added) {
            snprintf(g_game.lastEvent, sizeof(g_game.lastEvent),
                     "ENQUEUED Customer #%d '%s' (Anger: %d%%) at REAR.",
                     added->id, added->name, added->anger);
        }
        buildStateJson(stateJson, 65536);
        sendJsonResponse(client, 200, stateJson);
    } else if (strcmp(method, "PUT") == 0 && strcmp(path, "/api/queue") == 0) {
        int id = 0;
        char name[MAX_NAME_LEN] = "";
        int anger = -1;
        extractQueryInt(fullPath, "id", &id);
        extractJsonString(body, "name", name, sizeof(name));
        extractJsonInt(body, "anger", &anger);
        if (!updateCustomer(&g_queue, id, name, anger)) {
            sendJsonResponse(client, 404, "{\"error\":\"Customer ID not found\"}");
            free(stateJson);
            return;
        }
        snprintf(g_game.lastEvent, sizeof(g_game.lastEvent),
                 "UPDATED Customer #%d in Linked-List Queue.", id);
        buildStateJson(stateJson, 65536);
        sendJsonResponse(client, 200, stateJson);
    } else if (strcmp(method, "DELETE") == 0 && strcmp(path, "/api/queue") == 0) {
        char action[32] = "dequeue";
        extractQueryStr(fullPath, "action", action, sizeof(action));
        if (strcmp(action, "clear") == 0) {
            clearQueue(&g_queue);
            snprintf(g_game.lastEvent, sizeof(g_game.lastEvent),
                     "Cleared all customers from the queue.");
        } else {
            CustomerNode removed;
            if (!dequeueCustomer(&g_queue, &removed)) {
                sendJsonResponse(client, 400, "{\"error\":\"Queue Underflow: Queue is empty\"}");
                free(stateJson);
                return;
            }
            snprintf(g_game.lastEvent, sizeof(g_game.lastEvent),
                     "DEQUEUED Front Customer #%d '%s' (FIFO).", removed.id, removed.name);
        }
        buildStateJson(stateJson, 65536);
        sendJsonResponse(client, 200, stateJson);
    } else if (strcmp(method, "POST") == 0 && strcmp(path, "/api/queue/wave") == 0) {
        int count = 5;
        extractJsonInt(body, "count", &count);
        if (count < 1) count = 1;
        if (count > 15) count = 15;
        enqueueSampleCustomers(&g_queue, count);
        snprintf(g_game.lastEvent, sizeof(g_game.lastEvent),
                 "ENQUEUED %d sample customers to REAR.", count);
        buildStateJson(stateJson, 65536);
        sendJsonResponse(client, 200, stateJson);
    } else if (strcmp(method, "POST") == 0 && strcmp(path, "/api/questions") == 0) {
        char topic[32] = "DSA", text[MAX_TEXT_LEN] = "";
        char o0[MAX_OPT_LEN] = "", o1[MAX_OPT_LEN] = "", o2[MAX_OPT_LEN] = "";
        int correct = 0;
        extractJsonString(body, "topic", topic, sizeof(topic));
        extractJsonString(body, "text", text, sizeof(text));
        extractJsonString(body, "opt0", o0, sizeof(o0));
        extractJsonString(body, "opt1", o1, sizeof(o1));
        extractJsonString(body, "opt2", o2, sizeof(o2));
        extractJsonInt(body, "correctIndex", &correct);
        if (text[0] == '\0' || o0[0] == '\0' || o1[0] == '\0' || o2[0] == '\0') {
            sendJsonResponse(client, 400, "{\"error\":\"All question fields are required\"}");
            free(stateJson);
            return;
        }
        int newId = createQuestion(&g_qbank, topic, text, o0, o1, o2, correct);
        if (newId < 0) {
            sendJsonResponse(client, 400, "{\"error\":\"Question bank array is full or invalid option\"}");
            free(stateJson);
            return;
        }
        snprintf(g_game.lastEvent, sizeof(g_game.lastEvent),
                 "CREATED Question #%d in Array Question Bank.", newId);
        buildStateJson(stateJson, 65536);
        sendJsonResponse(client, 200, stateJson);
    } else if (strcmp(method, "PUT") == 0 && strcmp(path, "/api/questions") == 0) {
        int id = 0, correct = 0;
        char topic[32] = "", text[MAX_TEXT_LEN] = "";
        char o0[MAX_OPT_LEN] = "", o1[MAX_OPT_LEN] = "", o2[MAX_OPT_LEN] = "";
        extractQueryInt(fullPath, "id", &id);
        extractJsonString(body, "topic", topic, sizeof(topic));
        extractJsonString(body, "text", text, sizeof(text));
        extractJsonString(body, "opt0", o0, sizeof(o0));
        extractJsonString(body, "opt1", o1, sizeof(o1));
        extractJsonString(body, "opt2", o2, sizeof(o2));
        extractJsonInt(body, "correctIndex", &correct);
        if (!updateQuestion(&g_qbank, id, topic, text, o0, o1, o2, correct)) {
            sendJsonResponse(client, 404, "{\"error\":\"Question ID not found or invalid\"}");
            free(stateJson);
            return;
        }
        snprintf(g_game.lastEvent, sizeof(g_game.lastEvent),
                 "UPDATED Question #%d in Array.", id);
        buildStateJson(stateJson, 65536);
        sendJsonResponse(client, 200, stateJson);
    } else if (strcmp(method, "DELETE") == 0 && strcmp(path, "/api/questions") == 0) {
        int id = 0;
        extractQueryInt(fullPath, "id", &id);
        if (!deleteQuestion(&g_qbank, id)) {
            sendJsonResponse(client, 404, "{\"error\":\"Question ID not found\"}");
            free(stateJson);
            return;
        }
        snprintf(g_game.lastEvent, sizeof(g_game.lastEvent),
                 "DELETED Question #%d and shifted Array elements.", id);
        buildStateJson(stateJson, 65536);
        sendJsonResponse(client, 200, stateJson);
    } else if (strcmp(method, "POST") == 0 && strcmp(path, "/api/questions/reset") == 0) {
        loadDefaultQuestions(&g_qbank);
        snprintf(g_game.lastEvent, sizeof(g_game.lastEvent),
                 "Reset Array Question Bank to %d default DSA questions.", g_qbank.count);
        buildStateJson(stateJson, 65536);
        sendJsonResponse(client, 200, stateJson);
    } else if (strcmp(method, "POST") == 0 && strcmp(path, "/api/game/start") == 0) {
        int waveSize = 5;
        int keepCurrent = 0;
        extractJsonInt(body, "waveSize", &waveSize);
        extractJsonInt(body, "keepCurrent", &keepCurrent);
        startGame(waveSize, keepCurrent);
        buildStateJson(stateJson, 65536);
        sendJsonResponse(client, 200, stateJson);
    } else if (strcmp(method, "POST") == 0 && strcmp(path, "/api/game/answer") == 0) {
        int opt = -1;
        extractJsonInt(body, "optionIndex", &opt);
        if (opt < 0 || opt >= NUM_OPTIONS) {
            sendJsonResponse(client, 400, "{\"error\":\"Invalid optionIndex\"}");
            free(stateJson);
            return;
        }
        submitGameAnswer(opt);
        buildStateJson(stateJson, 65536);
        sendJsonResponse(client, 200, stateJson);
    } else if (strcmp(method, "POST") == 0 && strcmp(path, "/api/game/tick") == 0) {
        tickGameAnger();
        buildStateJson(stateJson, 65536);
        sendJsonResponse(client, 200, stateJson);
    } else {
        sendJsonResponse(client, 404, "{\"error\":\"Unknown endpoint\"}");
    }

    free(stateJson);
}

int main(int argc, char *argv[]) {
    int port = DEFAULT_PORT;
    if (argc > 1) {
        int p = atoi(argv[1]);
        if (p > 0 && p <= 65535) port = p;
    }

    srand((unsigned int)time(NULL));
    initQueue(&g_queue);
    loadDefaultQuestions(&g_qbank);
    enqueueSampleCustomers(&g_queue, 5);
    initGame();

    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        fprintf(stderr, "WSAStartup failed.\n");
        return 1;
    }

    SOCKET serverSock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (serverSock == INVALID_SOCKET) {
        fprintf(stderr, "Socket creation failed.\n");
        WSACleanup();
        return 1;
    }

    int opt = 1;
    setsockopt(serverSock, SOL_SOCKET, SO_REUSEADDR, (const char *)&opt, sizeof(opt));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = htons((u_short)port);

    if (bind(serverSock, (struct sockaddr *)&addr, sizeof(addr)) == SOCKET_ERROR) {
        fprintf(stderr, "Bind failed on 127.0.0.1:%d (error %d).\n", port, WSAGetLastError());
        closesocket(serverSock);
        WSACleanup();
        return 1;
    }

    if (listen(serverSock, SOMAXCONN) == SOCKET_ERROR) {
        fprintf(stderr, "Listen failed.\n");
        closesocket(serverSock);
        WSACleanup();
        return 1;
    }

    printf("Ticket Counter Web Server running at http://localhost:%d/\n", port);
    fflush(stdout);

    while (1) {
        SOCKET clientSock = accept(serverSock, NULL, NULL);
        if (clientSock == INVALID_SOCKET) continue;
        handleRequest(clientSock);
        closesocket(clientSock);
    }

    closesocket(serverSock);
    WSACleanup();
    clearQueue(&g_queue);
    return 0;
}
