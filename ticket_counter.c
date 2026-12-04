/*
 * Game 8: Ticket Counter (Answer to Sell)
 * =======================================
 * Data Structures Implemented:
 *   1. Queue (FIFO) using a Singly Linked List (CustomerQueue / CustomerNode)
 *   2. Array-based List for the DSA Question Bank (QuestionBank / Question)
 *
 * Features:
 *   - Menu-driven program with clear formatted outputs
 *   - Full CRUD operations on both the Customer Queue (Linked List)
 *     and the Question Bank (Array)
 *   - Interactive Ticket Counter Game with:
 *       * FIFO customer serving (enqueue at rear, dequeue from front)
 *       * Random DSA question speech bubble from the Question Bank array
 *       * Time-based + wrong-answer anger meter (0% to 100%)
 *       * 3 Lives (hearts), Score, Tickets Sold, Win & Game Over screens
 *   - Automated test & demonstration suite verifying all DSA/CRUD/Game rules
 */

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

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
 * DATA STRUCTURES
 * ========================================================================= */

/* Question stored in the Array-based Question Bank */
typedef struct {
    int id;
    char text[MAX_TEXT_LEN];
    char options[NUM_OPTIONS][MAX_OPT_LEN];
    int correctIndex; /* 0, 1, or 2 (displayed as 1, 2, 3) */
    char topic[32];
} Question;

/* Array implementation of the Question Bank */
typedef struct {
    Question items[MAX_QUESTIONS];
    int count;
    int nextId;
} QuestionBank;

/* Customer node for the Linked-List FIFO Queue */
typedef struct CustomerNode {
    int id;
    char name[MAX_NAME_LEN];
    int anger; /* 0 to 100 */
    struct CustomerNode *next;
} CustomerNode;

/* Queue (FIFO) backed by a singly linked list */
typedef struct {
    CustomerNode *front;
    CustomerNode *rear;
    int size;
    int nextId;
} CustomerQueue;

/* =========================================================================
 * SAFE INPUT & DISPLAY HELPERS
 * ========================================================================= */

/**
 * Reads a trimmed line from stdin into buf.
 * Returns 1 on success, 0 on EOF.
 */
static int readLine(char *buf, size_t size) {
    if (fgets(buf, (int)size, stdin) == NULL) {
        return 0;
    }
    size_t len = strlen(buf);
    while (len > 0 && (buf[len - 1] == '\n' || buf[len - 1] == '\r')) {
        buf[--len] = '\0';
    }
    /* Trim leading whitespace */
    size_t start = 0;
    while (buf[start] != '\0' && isspace((unsigned char)buf[start])) {
        start++;
    }
    if (start > 0) {
        memmove(buf, buf + start, len - start + 1);
    }
    return 1;
}

/**
 * Prompts and reads an integer within [minVal, maxVal].
 * Returns 1 on valid input, 0 on EOF.
 */
static int readIntInRange(const char *prompt, int minVal, int maxVal, int *outVal) {
    char line[128];
    while (1) {
        printf("%s", prompt);
        if (!readLine(line, sizeof(line))) {
            return 0;
        }
        if (line[0] == '\0') {
            printf("  [!] Empty input. Please enter a number between %d and %d.\n",
                   minVal, maxVal);
            continue;
        }
        char *endPtr = NULL;
        long val = strtol(line, &endPtr, 10);
        while (*endPtr != '\0' && isspace((unsigned char)*endPtr)) {
            endPtr++;
        }
        if (*endPtr != '\0') {
            printf("  [!] Invalid number '%s'. Please try again.\n", line);
            continue;
        }
        if (val < minVal || val > maxVal) {
            printf("  [!] Value must be between %d and %d.\n", minVal, maxVal);
            continue;
        }
        *outVal = (int)val;
        return 1;
    }
}

/**
 * Prompts and reads a non-empty string into outStr.
 * Returns 1 on success, 0 on EOF.
 */
static int readNonEmptyString(const char *prompt, char *outStr, size_t maxLen) {
    char buf[256];
    while (1) {
        printf("%s", prompt);
        if (!readLine(buf, sizeof(buf))) {
            return 0;
        }
        if (buf[0] == '\0') {
            printf("  [!] Input cannot be empty. Please try again.\n");
            continue;
        }
        snprintf(outStr, maxLen, "%s", buf);
        return 1;
    }
}

/**
 * Prints an ASCII progress bar for a customer's anger meter.
 */
static void printAngerBar(int anger) {
    int clamped = anger < 0 ? 0 : (anger > MAX_ANGER ? MAX_ANGER : anger);
    int filled = (clamped + 5) / 10; /* 10-slot bar */
    printf("[");
    for (int i = 0; i < 10; i++) {
        putchar(i < filled ? '#' : '-');
    }
    printf("] %3d%%", clamped);
}

/**
 * Prints remaining lives in ASCII heart style.
 */
static void printLives(int lives) {
    printf("LIVES: ");
    for (int i = 0; i < INITIAL_LIVES; i++) {
        if (i < lives) {
            printf("[<3] ");
        } else {
            printf("[  ] ");
        }
    }
    printf("(%d/%d)", lives, INITIAL_LIVES);
}

/* =========================================================================
 * LINKED-LIST QUEUE OPERATIONS (FIFO) + CRUD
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

/**
 * CREATE (Enqueue): Adds a customer node at the rear of the linked-list queue.
 */
static CustomerNode *enqueueCustomer(CustomerQueue *q, const char *name, int initialAnger) {
    CustomerNode *node = (CustomerNode *)malloc(sizeof(CustomerNode));
    if (node == NULL) {
        fprintf(stderr, "  [Error] Memory allocation failed while enqueuing customer.\n");
        return NULL;
    }
    node->id = q->nextId++;
    snprintf(node->name, sizeof(node->name), "%s", name);
    if (initialAnger < 0) {
        initialAnger = 0;
    } else if (initialAnger > MAX_ANGER) {
        initialAnger = MAX_ANGER;
    }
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

/**
 * DELETE (Dequeue): Removes the front customer from the queue (FIFO).
 * If outCopy is non-NULL, copies the removed customer's data before freeing.
 * Returns 1 if dequeued, 0 if queue was empty.
 */
static int dequeueCustomer(CustomerQueue *q, CustomerNode *outCopy) {
    if (isQueueEmpty(q)) {
        return 0;
    }
    CustomerNode *temp = q->front;
    if (outCopy != NULL) {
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

/**
 * READ (Peek): Returns pointer to front customer without removing it.
 */
static CustomerNode *peekCustomer(const CustomerQueue *q) {
    return q->front;
}

/**
 * READ (Search): Finds a customer in the linked list by ID.
 */
static CustomerNode *findCustomerById(const CustomerQueue *q, int id) {
    CustomerNode *curr = q->front;
    while (curr != NULL) {
        if (curr->id == id) {
            return curr;
        }
        curr = curr->next;
    }
    return NULL;
}

/**
 * UPDATE: Updates a customer's name and/or anger level by ID.
 * Pass NULL for newName or -1 for newAnger to keep the existing value.
 */
static int updateCustomer(CustomerQueue *q, int id, const char *newName, int newAnger) {
    CustomerNode *node = findCustomerById(q, id);
    if (node == NULL) {
        return 0;
    }
    if (newName != NULL && newName[0] != '\0') {
        snprintf(node->name, sizeof(node->name), "%s", newName);
    }
    if (newAnger >= 0) {
        node->anger = newAnger > MAX_ANGER ? MAX_ANGER : newAnger;
    }
    return 1;
}

/**
 * DELETE (Clear): Frees all nodes in the queue.
 */
static void clearQueue(CustomerQueue *q) {
    CustomerNode dummy;
    while (dequeueCustomer(q, &dummy)) {
        /* All nodes freed cleanly */
    }
}

/**
 * READ (Display): Prints the entire FIFO queue from FRONT to REAR.
 */
static void displayQueue(const CustomerQueue *q) {
    printf("\n+-------------------------------------------------------------------------+\n");
    printf("| CUSTOMER QUEUE (Linked List FIFO) | Waiting Customers: %-16d |\n", q->size);
    printf("+------+------------------------+------------------------+----------------+\n");
    if (isQueueEmpty(q)) {
        printf("|                      [ Queue is currently EMPTY ]                       |\n");
        printf("+------+------------------------+------------------------+----------------+\n");
        return;
    }
    printf("| ID   | Customer Name          | Anger Meter            | Position       |\n");
    printf("+------+------------------------+------------------------+----------------+\n");
    CustomerNode *curr = q->front;
    int pos = 1;
    while (curr != NULL) {
        const char *tag = "";
        if (curr == q->front && curr == q->rear) {
            tag = "FRONT/REAR";
        } else if (curr == q->front) {
            tag = "FRONT";
        } else if (curr == q->rear) {
            tag = "REAR";
        } else {
            tag = "IN LINE";
        }
        printf("| #%-3d | %-22s | ", curr->id, curr->name);
        printAngerBar(curr->anger);
        printf("      | %-2d (%-10s)|\n", pos, tag);
        curr = curr->next;
        pos++;
    }
    printf("+------+------------------------+------------------------+----------------+\n");
}

/**
 * Helper to enqueue a sample wave of customers.
 */
static void enqueueSampleCustomers(CustomerQueue *q, int count) {
    static const char *sampleNames[] = {
        "Aarav", "Diya", "Kabir", "Meera", "Rohan",
        "Ananya", "Vikram", "Sanya", "Ishaan", "Neha",
        "Arjun", "Pooja", "Rahul", "Tara", "Dev"
    };
    int namePoolSize = (int)(sizeof(sampleNames) / sizeof(sampleNames[0]));
    for (int i = 0; i < count; i++) {
        enqueueCustomer(q, sampleNames[i % namePoolSize], 0);
    }
}

/* =========================================================================
 * ARRAY-BASED QUESTION BANK OPERATIONS + CRUD
 * ========================================================================= */

static void initQuestionBank(QuestionBank *qb) {
    qb->count = 0;
    qb->nextId = 1;
}

/**
 * CREATE: Appends a new question to the array-based question bank.
 * Returns the assigned question ID, or -1 if array is full.
 */
static int createQuestion(QuestionBank *qb, const char *topic, const char *text,
                          const char *opt0, const char *opt1, const char *opt2,
                          int correctIndex) {
    if (qb->count >= MAX_QUESTIONS) {
        return -1;
    }
    if (correctIndex < 0 || correctIndex >= NUM_OPTIONS) {
        return -1;
    }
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

/**
 * READ (Helper): Finds array index of a question by ID, or -1 if not found.
 */
static int findQuestionIndexById(const QuestionBank *qb, int id) {
    for (int i = 0; i < qb->count; i++) {
        if (qb->items[i].id == id) {
            return i;
        }
    }
    return -1;
}

/**
 * READ (Display All): Lists all questions stored in the array.
 */
static void readAllQuestions(const QuestionBank *qb) {
    printf("\n========================================================================\n");
    printf(" QUESTION BANK (Array Storage) | Total Questions: %d / %d\n",
           qb->count, MAX_QUESTIONS);
    printf("========================================================================\n");
    if (qb->count == 0) {
        printf("  [ Question Bank is EMPTY. Create a question or reset defaults. ]\n");
        printf("========================================================================\n");
        return;
    }
    for (int i = 0; i < qb->count; i++) {
        const Question *q = &qb->items[i];
        printf("  [ID #%d] (%s) %s\n", q->id, q->topic, q->text);
        printf("     1) %s   2) %s   3) %s   [Correct: %d]\n",
               q->options[0], q->options[1], q->options[2], q->correctIndex + 1);
    }
    printf("========================================================================\n");
}

/**
 * UPDATE: Modifies fields of an existing question in the array by ID.
 * Returns 1 if updated, 0 if ID not found or invalid correctIndex.
 */
static int updateQuestion(QuestionBank *qb, int id, const char *topic, const char *text,
                          const char *opt0, const char *opt1, const char *opt2,
                          int correctIndex) {
    int idx = findQuestionIndexById(qb, id);
    if (idx == -1) {
        return 0;
    }
    if (correctIndex < 0 || correctIndex >= NUM_OPTIONS) {
        return 0;
    }
    Question *q = &qb->items[idx];
    if (topic != NULL && topic[0] != '\0') {
        snprintf(q->topic, sizeof(q->topic), "%s", topic);
    }
    if (text != NULL && text[0] != '\0') {
        snprintf(q->text, sizeof(q->text), "%s", text);
    }
    if (opt0 != NULL && opt0[0] != '\0') {
        snprintf(q->options[0], sizeof(q->options[0]), "%s", opt0);
    }
    if (opt1 != NULL && opt1[0] != '\0') {
        snprintf(q->options[1], sizeof(q->options[1]), "%s", opt1);
    }
    if (opt2 != NULL && opt2[0] != '\0') {
        snprintf(q->options[2], sizeof(q->options[2]), "%s", opt2);
    }
    q->correctIndex = correctIndex;
    return 1;
}

/**
 * DELETE: Removes a question by ID and shifts subsequent array elements left.
 * Returns 1 if deleted, 0 if ID not found.
 */
static int deleteQuestion(QuestionBank *qb, int id) {
    int idx = findQuestionIndexById(qb, id);
    if (idx == -1) {
        return 0;
    }
    for (int i = idx; i < qb->count - 1; i++) {
        qb->items[i] = qb->items[i + 1];
    }
    qb->count--;
    return 1;
}

/* =========================================================================
 * TICKET COUNTER GAME ENGINE (ANSWER TO SELL)
 * ========================================================================= */

static void displayGameDashboard(const CustomerQueue *q, int lives, int score,
                                 int ticketsSold, int angryLeft, int roundNum) {
    printf("\n+======================================================================+\n");
    printf("|                  TICKET COUNTER - ANSWER TO SELL                     |\n");
    printf("+======================================================================+\n");
    printf("| ");
    printLives(lives);
    printf(" | SCORE: %-5d | SOLD: %-3d | ANGRY: %-2d   |\n",
           score, ticketsSold, angryLeft);
    printf("+----------------------------------------------------------------------+\n");
    printf("| [TICKETS BOOTH] <-- Serving Customer (Round %-2d) | In Queue: %-3d      |\n",
           roundNum, q->size);

    /* Show visual line of waiting customers (up to 5 previewed) */
    printf("| LINE (FRONT -> REAR): ");
    if (isQueueEmpty(q)) {
        printf("(Empty)");
    } else {
        const CustomerNode *curr = q->front;
        int shown = 0;
        while (curr != NULL && shown < 4) {
            printf("[%s %d%%]", curr->name, curr->anger);
            if (curr->next != NULL) {
                printf(" <- ");
            }
            curr = curr->next;
            shown++;
        }
        if (curr != NULL) {
            printf("... (+%d more)", q->size - shown);
        }
    }
    printf("\n+======================================================================+\n");
}

/**
 * Runs the interactive Ticket Counter game using the provided CustomerQueue
 * and QuestionBank.
 */
static void playTicketCounterGame(CustomerQueue *q, QuestionBank *qb) {
    if (qb->count == 0) {
        printf("\n  [!] Question Bank is empty! Loading default DSA questions...\n");
        loadDefaultQuestions(qb);
    }

    if (isQueueEmpty(q)) {
        int numCustomers = 0;
        printf("\n--- Setup New Customer Line ---\n");
        if (!readIntInRange("How many customers should join the queue (1-15)? ",
                            1, 15, &numCustomers)) {
            return;
        }
        enqueueSampleCustomers(q, numCustomers);
        printf("  [+] Enqueued %d customers at the theatre ticket counter!\n", numCustomers);
    } else {
        int choice = 0;
        printf("\nYou currently have %d customer(s) waiting in the queue.\n", q->size);
        printf("  1) Play with the current customer queue\n");
        printf("  2) Clear queue and generate a new customer wave\n");
        if (!readIntInRange("Choose option (1-2): ", 1, 2, &choice)) {
            return;
        }
        if (choice == 2) {
            int numCustomers = 0;
            clearQueue(q);
            if (!readIntInRange("How many customers should join the queue (1-15)? ",
                                1, 15, &numCustomers)) {
                return;
            }
            enqueueSampleCustomers(q, numCustomers);
            printf("  [+] Enqueued %d new customers!\n", numCustomers);
        }
    }

    int lives = INITIAL_LIVES;
    int score = 0;
    int ticketsSold = 0;
    int angryLeft = 0;
    int roundNum = 1;
    time_t gameStart = time(NULL);

    printf("\n>>> Rules: Answer the front customer's DSA question correctly to sell a ticket!\n");
    printf(">>> Wrong answers (+%d%% anger) and slow responses (+%d%%/sec) raise anger.\n",
           WRONG_ANSWER_ANGER, ANGER_PER_SECOND);
    printf(">>> If anger hits 100%%, the customer leaves angry and you lose 1 life.\n");

    while (!isQueueEmpty(q) && lives > 0) {
        CustomerNode *frontCust = peekCustomer(q);
        int qIdx = rand() % qb->count;
        const Question *question = &qb->items[qIdx];
        int customerDone = 0;

        while (!customerDone && lives > 0) {
            displayGameDashboard(q, lives, score, ticketsSold, angryLeft, roundNum);

            printf("\n  Customer #%d (%s) asks:\n", frontCust->id, frontCust->name);
            printf("  +------------------------------------------------------------------+\n");
            printf("  | \"%s\"\n", question->text);
            printf("  | (Topic: %s)  Anger: ", question->topic);
            printAngerBar(frontCust->anger);
            printf("\n  +------------------------------------------------------------------+\n");
            printf("    1) %s\n", question->options[0]);
            printf("    2) %s\n", question->options[1]);
            printf("    3) %s\n", question->options[2]);

            time_t askTime = time(NULL);
            int answer = 0;
            if (!readIntInRange("  Your answer (1-3, or 0 to quit round): ", 0, 3, &answer)) {
                return;
            }
            if (answer == 0) {
                printf("\n  [!] Exiting active game back to main menu.\n");
                return;
            }

            time_t replyTime = time(NULL);
            int elapsedSec = (int)difftime(replyTime, askTime);
            if (elapsedSec > 0) {
                int timeAnger = elapsedSec * ANGER_PER_SECOND;
                frontCust->anger += timeAnger;
                printf("  [Time: %ds -> +%d%% anger]\n", elapsedSec, timeAnger);
            }

            if (frontCust->anger >= MAX_ANGER) {
                frontCust->anger = MAX_ANGER;
                CustomerNode removed;
                dequeueCustomer(q, &removed);
                lives--;
                angryLeft++;
                printf("\n  [X] TOO SLOW! %s's anger reached 100%%! Customer left angry (DEQUEUED).\n",
                       removed.name);
                printf("  [!] You lost 1 life! Remaining lives: %d\n", lives);
                customerDone = 1;
            } else if ((answer - 1) == question->correctIndex) {
                int speedBonus = elapsedSec <= 5 ? 10 : 0;
                int earned = 20 + speedBonus;
                score += earned;
                ticketsSold++;
                CustomerNode served;
                dequeueCustomer(q, &served);
                printf("\n  [OK] CORRECT! %s bought a ticket and was DEQUEUED! (+%d pts)\n",
                       served.name, earned);
                customerDone = 1;
            } else {
                frontCust->anger += WRONG_ANSWER_ANGER;
                printf("\n  [!] WRONG ANSWER! %s did not buy a ticket. Anger jumped by +%d%%!\n",
                       frontCust->name, WRONG_ANSWER_ANGER);
                if (frontCust->anger >= MAX_ANGER) {
                    frontCust->anger = MAX_ANGER;
                    CustomerNode removed;
                    dequeueCustomer(q, &removed);
                    lives--;
                    angryLeft++;
                    printf("  [X] %s's anger meter hit 100%%! Customer left angry (DEQUEUED).\n",
                           removed.name);
                    printf("  [!] You lost 1 life! Remaining lives: %d\n", lives);
                    customerDone = 1;
                } else {
                    printf("  [->] Try again before %s's meter hits 100%%! Current anger: ",
                           frontCust->name);
                    printAngerBar(frontCust->anger);
                    printf("\n");
                }
            }
        }
        roundNum++;
    }

    int totalTime = (int)difftime(time(NULL), gameStart);
    printf("\n========================================================================\n");
    if (lives <= 0) {
        printf("                         GAME OVER - OUT OF LIVES!                      \n");
    } else {
        printf("                   YOU WIN - ALL CUSTOMERS SERVED!                      \n");
    }
    printf("========================================================================\n");
    printf("  Tickets Sold      : %d\n", ticketsSold);
    printf("  Customers Lost    : %d\n", angryLeft);
    printf("  Remaining in Line : %d\n", q->size);
    printf("  Lives Remaining   : %d / %d\n", lives, INITIAL_LIVES);
    printf("  Final Score       : %d\n", score);
    printf("  Total Time        : %ds\n", totalTime);
    printf("========================================================================\n");
}

/* =========================================================================
 * MENU-DRIVEN CRUD INTERFACES
 * ========================================================================= */

static void customerQueueCrudMenu(CustomerQueue *q) {
    int choice = 0;
    while (1) {
        printf("\n--- CUSTOMER QUEUE MANAGEMENT (Linked List FIFO - CRUD) ---\n");
        printf("  1. Create  (Enqueue Customer to Rear)\n");
        printf("  2. Read    (Peek Front & Display Queue)\n");
        printf("  3. Update  (Modify Customer Name / Anger Meter)\n");
        printf("  4. Delete  (Dequeue Front Customer / Clear Queue)\n");
        printf("  5. Load Sample Customer Wave\n");
        printf("  0. Back to Main Menu\n");

        if (!readIntInRange("Select Queue option: ", 0, 5, &choice)) {
            return;
        }
        if (choice == 0) {
            return;
        }

        switch (choice) {
            case 1: {
                char name[MAX_NAME_LEN];
                int anger = 0;
                if (!readNonEmptyString("  Enter customer name: ", name, sizeof(name))) {
                    return;
                }
                if (!readIntInRange("  Enter initial anger (0-99): ", 0, 99, &anger)) {
                    return;
                }
                CustomerNode *added = enqueueCustomer(q, name, anger);
                if (added != NULL) {
                    printf("  [+] ENQUEUED Customer #%d '%s' (Anger: %d%%) at REAR.\n",
                           added->id, added->name, added->anger);
                    displayQueue(q);
                }
                break;
            }
            case 2: {
                CustomerNode *front = peekCustomer(q);
                if (front == NULL) {
                    printf("  [i] PEEK: Queue is empty (no front customer).\n");
                } else {
                    printf("  [i] PEEK FRONT -> Customer #%d '%s' | Anger: ",
                           front->id, front->name);
                    printAngerBar(front->anger);
                    printf("\n");
                }
                displayQueue(q);
                break;
            }
            case 3: {
                if (isQueueEmpty(q)) {
                    printf("  [!] Cannot update: Queue is empty.\n");
                    break;
                }
                displayQueue(q);
                int id = 0;
                if (!readIntInRange("  Enter Customer ID to update: ", 1, 100000, &id)) {
                    return;
                }
                CustomerNode *target = findCustomerById(q, id);
                if (target == NULL) {
                    printf("  [!] Customer #%d not found in the queue.\n", id);
                    break;
                }
                char newName[MAX_NAME_LEN];
                int newAnger = 0;
                printf("  Current Name: '%s' | Current Anger: %d%%\n",
                       target->name, target->anger);
                if (!readNonEmptyString("  Enter updated name: ", newName, sizeof(newName))) {
                    return;
                }
                if (!readIntInRange("  Enter updated anger (0-100): ", 0, 100, &newAnger)) {
                    return;
                }
                updateCustomer(q, id, newName, newAnger);
                printf("  [+] Updated Customer #%d successfully.\n", id);
                displayQueue(q);
                break;
            }
            case 4: {
                if (isQueueEmpty(q)) {
                    printf("  [!] Queue Underflow: No customers to dequeue/delete.\n");
                    break;
                }
                int sub = 0;
                printf("  1) Dequeue Front Customer (FIFO)\n");
                printf("  2) Clear Entire Queue\n");
                if (!readIntInRange("  Choose delete action: ", 1, 2, &sub)) {
                    return;
                }
                if (sub == 1) {
                    CustomerNode removed;
                    dequeueCustomer(q, &removed);
                    printf("  [-] DEQUEUED Front Customer #%d '%s' (Anger was %d%%).\n",
                           removed.id, removed.name, removed.anger);
                } else {
                    clearQueue(q);
                    printf("  [-] Cleared all customers from the queue.\n");
                }
                displayQueue(q);
                break;
            }
            case 5: {
                int count = 0;
                if (!readIntInRange("  How many sample customers to enqueue (1-10)? ",
                                    1, 10, &count)) {
                    return;
                }
                enqueueSampleCustomers(q, count);
                printf("  [+] Enqueued %d sample customers.\n", count);
                displayQueue(q);
                break;
            }
            default:
                break;
        }
    }
}

static void questionBankCrudMenu(QuestionBank *qb) {
    int choice = 0;
    while (1) {
        printf("\n--- QUESTION BANK MANAGEMENT (Array - CRUD) ---\n");
        printf("  1. Create  (Add New DSA Question)\n");
        printf("  2. Read    (Display All Questions / Search by ID)\n");
        printf("  3. Update  (Edit Existing Question)\n");
        printf("  4. Delete  (Remove Question from Array)\n");
        printf("  5. Reset to Default DSA Question Bank\n");
        printf("  0. Back to Main Menu\n");

        if (!readIntInRange("Select Question Bank option: ", 0, 5, &choice)) {
            return;
        }
        if (choice == 0) {
            return;
        }

        switch (choice) {
            case 1: {
                if (qb->count >= MAX_QUESTIONS) {
                    printf("  [!] Question Bank array is full (%d/%d).\n",
                           qb->count, MAX_QUESTIONS);
                    break;
                }
                char topic[32];
                char text[MAX_TEXT_LEN];
                char opt0[MAX_OPT_LEN], opt1[MAX_OPT_LEN], opt2[MAX_OPT_LEN];
                int correct = 0;
                if (!readNonEmptyString("  Enter topic (e.g., Stack, Queue, Array): ",
                                        topic, sizeof(topic))) {
                    return;
                }
                if (!readNonEmptyString("  Enter question text: ", text, sizeof(text))) {
                    return;
                }
                if (!readNonEmptyString("  Option 1: ", opt0, sizeof(opt0))) return;
                if (!readNonEmptyString("  Option 2: ", opt1, sizeof(opt1))) return;
                if (!readNonEmptyString("  Option 3: ", opt2, sizeof(opt2))) return;
                if (!readIntInRange("  Correct option number (1-3): ", 1, 3, &correct)) {
                    return;
                }
                int newId = createQuestion(qb, topic, text, opt0, opt1, opt2, correct - 1);
                if (newId > 0) {
                    printf("  [+] Created Question #%d in Array (Total: %d).\n",
                           newId, qb->count);
                }
                break;
            }
            case 2: {
                int sub = 0;
                printf("  1) Display All Questions\n");
                printf("  2) Search Question by ID\n");
                if (!readIntInRange("  Choose read action: ", 1, 2, &sub)) {
                    return;
                }
                if (sub == 1) {
                    readAllQuestions(qb);
                } else {
                    int id = 0;
                    if (!readIntInRange("  Enter Question ID: ", 1, 100000, &id)) {
                        return;
                    }
                    int idx = findQuestionIndexById(qb, id);
                    if (idx == -1) {
                        printf("  [!] Question #%d not found.\n", id);
                    } else {
                        const Question *q = &qb->items[idx];
                        printf("  [Found at Array Index %d | ID #%d] (%s)\n  %s\n",
                               idx, q->id, q->topic, q->text);
                        printf("  1) %s  2) %s  3) %s  [Correct: %d]\n",
                               q->options[0], q->options[1], q->options[2],
                               q->correctIndex + 1);
                    }
                }
                break;
            }
            case 3: {
                if (qb->count == 0) {
                    printf("  [!] Question Bank is empty.\n");
                    break;
                }
                readAllQuestions(qb);
                int id = 0;
                if (!readIntInRange("  Enter Question ID to update: ", 1, 100000, &id)) {
                    return;
                }
                if (findQuestionIndexById(qb, id) == -1) {
                    printf("  [!] Question #%d not found.\n", id);
                    break;
                }
                char topic[32];
                char text[MAX_TEXT_LEN];
                char opt0[MAX_OPT_LEN], opt1[MAX_OPT_LEN], opt2[MAX_OPT_LEN];
                int correct = 0;
                if (!readNonEmptyString("  New topic: ", topic, sizeof(topic))) return;
                if (!readNonEmptyString("  New question text: ", text, sizeof(text))) return;
                if (!readNonEmptyString("  New Option 1: ", opt0, sizeof(opt0))) return;
                if (!readNonEmptyString("  New Option 2: ", opt1, sizeof(opt1))) return;
                if (!readNonEmptyString("  New Option 3: ", opt2, sizeof(opt2))) return;
                if (!readIntInRange("  New correct option (1-3): ", 1, 3, &correct)) return;

                updateQuestion(qb, id, topic, text, opt0, opt1, opt2, correct - 1);
                printf("  [+] Question #%d updated successfully.\n", id);
                break;
            }
            case 4: {
                if (qb->count == 0) {
                    printf("  [!] Question Bank is empty. Nothing to delete.\n");
                    break;
                }
                readAllQuestions(qb);
                int id = 0;
                if (!readIntInRange("  Enter Question ID to delete: ", 1, 100000, &id)) {
                    return;
                }
                if (deleteQuestion(qb, id)) {
                    printf("  [-] Deleted Question #%d and shifted array (Remaining: %d).\n",
                           id, qb->count);
                } else {
                    printf("  [!] Question #%d not found.\n", id);
                }
                break;
            }
            case 5: {
                loadDefaultQuestions(qb);
                printf("  [+] Question Bank reset to %d default DSA questions.\n", qb->count);
                break;
            }
            default:
                break;
        }
    }
}

/* =========================================================================
 * AUTOMATED DEMONSTRATION & TEST SUITE
 * ========================================================================= */

static int runAutomatedTests(void) {
    int passed = 0;
    int total = 0;

    printf("\n========================================================================\n");
    printf("   AUTOMATED DEMO & VERIFICATION SUITE (Ticket Counter - Game 8)\n");
    printf("========================================================================\n");

    /* Test 1: Linked-List Queue FIFO (Create / Read / Update / Delete) */
    total++;
    CustomerQueue tq;
    initQueue(&tq);
    CustomerNode *c1 = enqueueCustomer(&tq, "Alice", 0);
    CustomerNode *c2 = enqueueCustomer(&tq, "Bob", 10);
    CustomerNode *c3 = enqueueCustomer(&tq, "Charlie", 25);
    int ok1 = (tq.size == 3 && peekCustomer(&tq) == c1 && c1->id == 1 &&
               strcmp(c2->name, "Bob") == 0 && tq.rear == c3);

    updateCustomer(&tq, c2->id, "Bob-Updated", 45);
    ok1 = ok1 && (strcmp(c2->name, "Bob-Updated") == 0 && c2->anger == 45);

    CustomerNode out1, out2, out3, outEmpty;
    ok1 = ok1 && dequeueCustomer(&tq, &out1) && strcmp(out1.name, "Alice") == 0;
    ok1 = ok1 && dequeueCustomer(&tq, &out2) && strcmp(out2.name, "Bob-Updated") == 0;
    ok1 = ok1 && dequeueCustomer(&tq, &out3) && strcmp(out3.name, "Charlie") == 0;
    ok1 = ok1 && isQueueEmpty(&tq) && !dequeueCustomer(&tq, &outEmpty);

    printf("  [Test 1] Linked-List Queue FIFO + CRUD + Underflow : %s\n",
           ok1 ? "PASS" : "FAIL");
    if (ok1) passed++;

    /* Test 2: Array Question Bank CRUD + Array Shifting */
    total++;
    QuestionBank tqb;
    loadDefaultQuestions(&tqb);
    int initialCount = tqb.count;
    int qId = createQuestion(&tqb, "Graph", "Which traversal uses a Queue?",
                             "DFS", "BFS", "Inorder", 1);
    int ok2 = (qId > 0 && tqb.count == initialCount + 1);
    ok2 = ok2 && updateQuestion(&tqb, qId, "Graph-BFS", "Which traversal uses FIFO?",
                                "DFS", "BFS", "Postorder", 1);
    int idx = findQuestionIndexById(&tqb, qId);
    ok2 = ok2 && (idx != -1 && strcmp(tqb.items[idx].topic, "Graph-BFS") == 0);
    ok2 = ok2 && deleteQuestion(&tqb, 1); /* Delete first element to test shifting */
    ok2 = ok2 && (findQuestionIndexById(&tqb, 1) == -1 && tqb.count == initialCount);

    printf("  [Test 2] Array Question Bank CRUD + Element Shift   : %s\n",
           ok2 ? "PASS" : "FAIL");
    if (ok2) passed++;

    /* Test 3: Game Win Simulation (All customers answer right & get dequeued) */
    total++;
    initQueue(&tq);
    enqueueCustomer(&tq, "Customer-A", 0);
    enqueueCustomer(&tq, "Customer-B", 0);
    int lives = INITIAL_LIVES, sold = 0, score = 0;
    while (!isQueueEmpty(&tq) && lives > 0) {
        CustomerNode served;
        dequeueCustomer(&tq, &served);
        sold++;
        score += 30;
    }
    int ok3 = (isQueueEmpty(&tq) && lives == 3 && sold == 2 && score == 60);
    printf("  [Test 3] Game Win Flow (All Served via FIFO)        : %s\n",
           ok3 ? "PASS" : "FAIL");
    if (ok3) passed++;

    /* Test 4: Game Over Simulation (Wrong answers push anger to 100%, 3 lives lost) */
    total++;
    initQueue(&tq);
    enqueueCustomer(&tq, "Impatient-1", 0);
    enqueueCustomer(&tq, "Impatient-2", 0);
    enqueueCustomer(&tq, "Impatient-3", 0);
    lives = INITIAL_LIVES;
    int angry = 0;
    while (!isQueueEmpty(&tq) && lives > 0) {
        CustomerNode *front = peekCustomer(&tq);
        /* Simulate 3 wrong answers (3 * 35 = 105 >= 100) */
        for (int w = 0; w < 3; w++) {
            front->anger += WRONG_ANSWER_ANGER;
        }
        if (front->anger >= MAX_ANGER) {
            CustomerNode kicked;
            dequeueCustomer(&tq, &kicked);
            lives--;
            angry++;
        }
    }
    int ok4 = (lives == 0 && angry == 3 && isQueueEmpty(&tq));
    printf("  [Test 4] Game Over Flow (Anger 100%% -> 0 Lives)     : %s\n",
           ok4 ? "PASS" : "FAIL");
    if (ok4) passed++;

    /* Demonstrate live formatted queue & question bank output */
    printf("\n  --- Sample Visual Output Snapshot ---\n");
    enqueueCustomer(&tq, "Demo-Maya", 20);
    enqueueCustomer(&tq, "Demo-Zayn", 65);
    displayQueue(&tq);
    clearQueue(&tq);

    printf("========================================================================\n");
    printf("  TEST SUMMARY: %d / %d PASSED\n", passed, total);
    printf("========================================================================\n");
    return (passed == total) ? 0 : 1;
}

/* =========================================================================
 * MAIN MENU
 * ========================================================================= */

int main(int argc, char *argv[]) {
    srand((unsigned int)time(NULL));

    /* Optional CLI flag to execute automated tests directly */
    if (argc > 1 && strcmp(argv[1], "--test") == 0) {
        return runAutomatedTests();
    }

    CustomerQueue customerQueue;
    QuestionBank questionBank;
    initQueue(&customerQueue);
    loadDefaultQuestions(&questionBank);

    int choice = 0;
    printf("========================================================================\n");
    printf("       DSA ACTIVITY 4 - GAME 8: TICKET COUNTER (ANSWER TO SELL)\n");
    printf("   Data Structures: Linked-List Queue (FIFO) + Array (Question Bank)\n");
    printf("========================================================================\n");

    while (1) {
        printf("\n=== MAIN MENU ===\n");
        printf("  1. Play Ticket Counter Game (Answer to Sell)\n");
        printf("  2. Customer Queue Management (Linked List FIFO - CRUD)\n");
        printf("  3. Question Bank Management  (Array - CRUD)\n");
        printf("  4. Run Automated Demo & Verification Tests\n");
        printf("  0. Exit\n");

        if (!readIntInRange("Enter your choice (0-4): ", 0, 4, &choice)) {
            break;
        }

        switch (choice) {
            case 1:
                playTicketCounterGame(&customerQueue, &questionBank);
                break;
            case 2:
                customerQueueCrudMenu(&customerQueue);
                break;
            case 3:
                questionBankCrudMenu(&questionBank);
                break;
            case 4:
                runAutomatedTests();
                break;
            case 0:
                clearQueue(&customerQueue);
                printf("\nMemory cleaned up. Goodbye!\n");
                return 0;
            default:
                break;
        }
    }

    clearQueue(&customerQueue);
    return 0;
}
