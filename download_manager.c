#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <sys/time.h>
#include <unistd.h>
#include <string.h>

#define MAX_DOWNLOADS 3
#define TIME_QUANTUM_MS 500

typedef struct {
    char fileName[100];
    float progress;
    int isComplete;
    int fileSizeMB;
} Download;

typedef struct DownloadNode {
    Download data;
    struct DownloadNode* next;
} DownloadNode;

typedef struct {
    DownloadNode* next;
    DownloadNode* prev;
    int count;
} DownloadQueue;

DownloadQueue queue;
int total_tasks_added = 0;

void initQueue(DownloadQueue *q) {
    q->next = NULL;
    q->prev = NULL;
    q->count = 0;
}

int isEmpty(DownloadQueue *q) {
    return q->next == NULL;
}

void enqueue(DownloadQueue *q, Download d) {
    DownloadNode* newNode = (DownloadNode*)malloc(sizeof(DownloadNode));
    newNode->data = d;
    newNode->next = NULL;

    if (isEmpty(q)) {
        q->next = newNode;
        q->prev = newNode;
    } else {
        q->prev->next = newNode;
        q->prev = newNode;
    }
    q->count++;
}

Download dequeue(DownloadQueue *q) {
    Download d = {0};
    if (isEmpty(q)) return d;

    DownloadNode* temp = q->next;
    d = temp->data;
    q->next = q->next->next;

    if (q->next == NULL) {
        q->prev = NULL;
    }

    free(temp);
    q->count--;
    return d;
}

DownloadNode* peek(DownloadQueue *q) {
    return q->next;
}

void setup_timer() {
    struct itimerval timer;

    timer.it_interval.tv_sec = 0;
    timer.it_interval.tv_usec = TIME_QUANTUM_MS * 1000;
    timer.it_value = timer.it_interval;

    setitimer(ITIMER_REAL, &timer, NULL);
}

void stop_timer() {
    struct itimerval timer = {0};
    setitimer(ITIMER_REAL, &timer, NULL);
}

void print_progress_bar(Download *d) {
    printf("\r\033[K"); // Clear current line
    printf("[%s] Progress: [", d->fileName);
    
    int width = 20;
    int pos = (int) ((d->progress / 100.0) * width);
    for (int i = 0; i < width; ++i) {
        if (i < pos) printf("=");
        else if (i == pos) printf(">");
        else printf(" ");
    }
    printf("] %.2f%%", d->progress);
    fflush(stdout);
}

void scheduler_handler(int signum) {
    if (isEmpty(&queue)) return;

    // Rotate: Dequeue current, if not complete enqueue back
    Download current = dequeue(&queue);
    
    if (!current.isComplete) {
        enqueue(&queue, current);
        // Only print context switch if there are multiple items
        if (queue.count > 1) {
            printf("\n\033[0;33mTime slice expired! Switching context to: %s\033[0m\n", 
                queue.next->data.fileName
            );
        }
    }
}

// Signal Handler: Adding new process (SIGINT -> Ctrl+C)
void add_process(int signum) {
    stop_timer();

    printf("\n\n\033[1;31m[INTERRUPT]: ADDING NEW PROCESS\033[0m\n");
    
    if (queue.count >= MAX_DOWNLOADS) {
        printf("\033[0;31mError: Download queue is full!\033[0m\n");
    } else {
        char buffer[100];
        int fileSize;

        printf("Enter file name: ");
        scanf("%s", buffer);

        printf("Enter file size (MB): ");
        scanf("%d", &fileSize);

        Download newDownload;
        strcpy(newDownload.fileName, buffer);
        newDownload.progress = 0.0;
        newDownload.isComplete = 0;
        newDownload.fileSizeMB = fileSize;

        enqueue(&queue, newDownload);
        total_tasks_added++;
        
        printf("\033[0;32mAdded '%s' to queue.\033[0m\n", buffer);
    }

    sleep(1);
    setup_timer();
}

int main() {
    signal(SIGALRM, scheduler_handler); // Timer calls 'scheduler_handler'
    signal(SIGINT, add_process); // Ctrl+C calls 'add_process'

    initQueue(&queue);

    // Initial fake download
    Download d1;
    strcpy(d1.fileName, "dotnet-sdk-8.0.414-win-x64");
    d1.progress = 0.0;
    d1.isComplete = 0;
    d1.fileSizeMB = 210;
    enqueue(&queue, d1);
    total_tasks_added++;

    printf("\033[2J\033[H"); // Clear screen
    printf("DOWNLOAD MANAGER SIMULATION\n");
    printf("Press Ctrl+C to add a new download.\n");
    sleep(2);

    setup_timer();

    while (1) {
        if (total_tasks_added >= MAX_DOWNLOADS && isEmpty(&queue)) {
            stop_timer();
            printf("\n\n\033[1;32mMax downloads reached and all tasks are completed.\033[0m\n");
            break;
        }

        DownloadNode *currentNode = peek(&queue);
        if (currentNode != NULL && !currentNode->data.isComplete) {
            // Random internet speed 1 - 8 Mbps
            float internetSpeed = (float)((rand() % 8) + 1);
            // Download progress calculation (speed / size * 100)
            float progressIncrease = (internetSpeed / currentNode->data.fileSizeMB) * 100;

            currentNode->data.progress += progressIncrease;
            
            // Check completion
            if (currentNode->data.progress >= 100) {
                currentNode->data.progress = 100;
                currentNode->data.isComplete = 1;
                print_progress_bar(&currentNode->data);
                printf("\n\033[1;32m[COMPLETE] %s has finished downloading!\033[0m\n", 
                       currentNode->data.fileName);
                
                // Force scheduler to remove it
                scheduler_handler(SIGALRM);
            } else {
                print_progress_bar(&currentNode->data);
            }
        }
        
        // Delay so we can see the text
        usleep(100000); // 0.1 seconds
    }

    return 0;
}