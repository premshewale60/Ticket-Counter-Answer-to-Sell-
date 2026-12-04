# DSA Activity 4 — Game 8: Ticket Counter (Answer to Sell)

## Problem Statement Selected
**Game 8: Ticket Counter (Answer to Sell)** from the DSA Game Challenges PDF.

> You run a ticket counter at a theatre. Customers stand in a line and each one asks you a DSA question before buying. Correct answers sell a ticket and dequeue the customer; wrong answers or slow replies raise the customer's anger meter. When a customer's anger reaches 100%, they leave angry and you lose a life (out of 3 lives).

---

## Data Structures Implemented
1. **Queue (FIFO) via Singly Linked List (`CustomerQueue` / `CustomerNode`)**
   - `front` and `rear` pointers with `size` tracking.
   - Supports `enqueueCustomer` (insert at rear), `dequeueCustomer` (remove from front), `peekCustomer`, `findCustomerById`, `updateCustomer`, `displayQueue`, and `clearQueue`.
2. **Array-Based List (`QuestionBank` / `Question`)**
   - Contiguous array `items[MAX_QUESTIONS]` (`MAX_QUESTIONS = 50`) with `count` tracking.
   - Preloaded with 10 DSA questions (Queue, Stack, Array, Linked List, Sorting).

---

## Menu-Driven Features & CRUD Operations

### 1. Play Ticket Counter Game (Answer to Sell)
- Play with an existing customer queue or generate a new customer wave (1–15 customers).
- Front customer asks a random question from the Question Bank array.
- **Correct answer**: Sells ticket, adds score (`+20` + `+10` speed bonus if answered within 5s), and **dequeues** customer (FIFO).
- **Wrong answer**: Adds `+35%` to customer anger; player can retry until anger hits `100%`.
- **Time-based anger**: Adds `+4%` per second spent answering.
- **Anger = 100%**: Customer leaves angry (**dequeued**) and player loses 1 life (`3 -> 2 -> 1 -> 0`).
- Displays Win screen when all customers are served or Game Over screen when lives reach `0`.

### 2. Customer Queue Management (Linked List FIFO — CRUD)
- **Create**: Enqueue a new customer at the rear with name and initial anger (`0–99`).
- **Read**: Peek at the front customer and display the full `FRONT -> REAR` queue table.
- **Update**: Modify a customer's name and anger meter by ID.
- **Delete**: Dequeue the front customer (FIFO) or clear the entire queue.

### 3. Question Bank Management (Array — CRUD)
- **Create**: Append a new DSA question (topic, text, 3 options, correct option) to the array.
- **Read**: Display all questions or search a question by ID.
- **Update**: Edit an existing question's topic, text, options, or correct answer.
- **Delete**: Remove a question by ID and shift remaining array elements left.

### 4. Automated Demo & Verification Suite
- Runs 4 built-in tests verifying Linked-List Queue FIFO + CRUD + underflow, Array Question Bank CRUD + shifting, Game Win flow, and Game Over flow.

---

## Build & Run

```powershell
gcc -Wall -Wextra -Werror -std=c11 ticket_counter.c -o ticket_counter.exe
```

Run interactively:
```powershell
.\ticket_counter.exe
```

Run the automated test suite directly:
```powershell
.\ticket_counter.exe --test
```
