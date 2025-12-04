#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <sys/time.h>
#include <unistd.h>
#include <string.h>

#define MAX_DOWNLOADS 5
#define TIME_QUANTUM_MS 500

typedef struct {
    char fileName[100];
    float progress;
    int fileSizeMB;
} Download;

typedef struct DownloadNode {
    Download data;
    struct DownloadNode* next;
} DownloadNode;

DownloadNode* head = NULL;
DownloadNode* current = NULL;
int total_tasks_added = 0;

void enqueue(Download d) {
    DownloadNode* newNode = (DownloadNode*)malloc(sizeof(DownloadNode));
    newNode->data = d;

    if(head == NULL){
        head = newNode;
        head->next = head;
        current = head;
    } else{
        DownloadNode* tail = head;
        while(tail->next != head){
            tail = tail->next;
        }

        tail->next = newNode;
        newNode->next = head;
    }
    total_tasks_added++;
}

void dequeue() {
    if(head == NULL || current == NULL) return;

    DownloadNode* temp = current;

    if(temp->next == temp){
        head = NULL;
        current = NULL;
    } else{
        DownloadNode* prev = head;
        while(prev->next != temp){
            prev = prev->next;
        }
        prev->next = temp->next;

        if(temp == head){
            head = temp->next;
        }

        current = prev->next;
    }

    free(temp);
    total_tasks_added--;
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

void print_progress_bar(DownloadNode *d) {
    printf("\r\033[K"); // Clear current line
    printf("[%s] Progress: [", d->data.fileName);
    
    int width = 20;
    int pos = (int) ((d->data.progress / 100.0) * width);
    for (int i = 0; i < width; ++i) {
        if (i < pos) printf("=");
        else if (i == pos) printf(">");
        else printf(" ");
    }
    printf("] %.2f%%", d->data.progress);
    fflush(stdout);
}

void scheduler_handler(int signum) {
    if (head == NULL) return;

    current = current->next;

    if(total_tasks_added > 1){
        printf("\n\033[0;33mTime slice expired! Switching context to: %s\033[0m\n", 
            current->data.fileName
        );
    }
}

// Signal Handler: Adding new process (SIGINT -> Ctrl+C)
void add_process(int signum) {
    stop_timer();

    printf("\n\n\033[1;31m[INTERRUPT]: ADDING NEW PROCESS\033[0m\n");
    
    if (total_tasks_added >= MAX_DOWNLOADS) {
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
        newDownload.fileSizeMB = fileSize;

        enqueue(newDownload);
        
        printf("\033[0;32mAdded '%s' to queue.\033[0m\n", buffer);
    }

    sleep(1);
    setup_timer();
}

int main() {
    signal(SIGALRM, scheduler_handler); // Timer calls 'scheduler_handler'
    signal(SIGINT, add_process); // Ctrl+C calls 'add_process'

    sigset_t block_alarm;
    sigemptyset(&block_alarm);
    sigaddset(&block_alarm, SIGALRM);

    // Initial fake download
    Download d1;
    strcpy(d1.fileName, "dotnet-sdk-8.0.414-win-x64");
    d1.progress = 0.0;
    d1.fileSizeMB = 800;
    enqueue(d1);

    printf("\033[2J\033[H"); // Clear screen
    printf("DOWNLOAD MANAGER SIMULATION\n");
    printf("Queue Limit: %d tasks.\n", MAX_DOWNLOADS);
    printf("Program finished after all process is completed.\n");
    printf("Press Ctrl+C to add a new download.\n");
    sleep(8);

    setup_timer();

    while (1) {
        if (total_tasks_added == 0) {
            stop_timer();
            printf("\n\n\033[1;32mAll tasks are completed. Queue Empty.\033[0m\n");
            break;
        }

        if (current != NULL) {
            // Critical Section
            sigprocmask(SIG_BLOCK, &block_alarm, NULL);

            // Random internet speed 1 - 8 Mbps
            float internetSpeed = (float)((rand() % 8) + 1);
            // Download progress calculation (speed / size * 100)
            float progressIncrease = (internetSpeed / current->data.fileSizeMB) * 100;

            current->data.progress += progressIncrease;
            
            // Check completion
            if (current->data.progress >= 100) {
                current->data.progress = 100;
                print_progress_bar(current);
                printf("\n\033[1;32m[COMPLETE] %s has finished downloading!\033[0m\n", 
                       current->data.fileName);
                
                dequeue();
            } else {
                print_progress_bar(current);
            }

            // Unblock after process is finished
            sigprocmask(SIG_UNBLOCK, &block_alarm, NULL);
        }
        
        // Delay so we can see the text
        usleep(100000); // 0.1 seconds
    }

    return 0;
}