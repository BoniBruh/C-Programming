#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <string.h> // Include <string.h>
#include <fcntl.h>  // Include <fcntl.h>
#include <signal.h> // Include <signal.h>

#define MAX_WORD_LENGTH 100
#define MAX_STUDENT_ID_LENGTH 50
#define MAX_STUDENT_PROGRAMS 10
#define LINE_1_WORDS 5 // Define LINE_1_WORDS
#define LINE_2_WORDS 7 // Define LINE_2_WORDS
#define LINE_3_WORDS 5 // Define LINE_3_WORDS

// Global flag for Ctrl+C signal
volatile sig_atomic_t running = 1;

// Mutex for thread-safe access to the log file
pthread_mutex_t mutex_logfile = PTHREAD_MUTEX_INITIALIZER;

// Function prototypes
void *collect_haikus(void *arg);
void log_haiku(const char *student_id, const char *haiku);
void sigint_handler(int signum);

int main(int argc, char *argv[]) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <student_program> [<student_program> ...]\n", argv[0]);
        return 1;
    }

    // Register Ctrl+C signal handler
    signal(SIGINT, sigint_handler);

    printf("Haiku Collector is running...\n");

    // Create pipes for communication with student programs
    int student_pipes[MAX_STUDENT_PROGRAMS][2];
    for (int i = 0; i < argc - 1; i++) {
        if (pipe(student_pipes[i]) == -1) {
            perror("Error: Pipe creation failed");
            return 1;
        }
    }

    // Set pipes to non-blocking mode
    for (int i = 0; i < argc - 1; i++) {
        fcntl(student_pipes[i][0], F_SETFL, O_NONBLOCK);
    }

    // Collect Haikus from student programs
    pthread_t threads[MAX_STUDENT_PROGRAMS];
    for (int i = 0; i < argc - 1; i++) {
        pthread_create(&threads[i], NULL, collect_haikus, (void *)&student_pipes[i][0]);
    }

    // Wait for Ctrl+C signal to exit
    while (running) {
        sleep(1); // Sleep to avoid busy-waiting
    }

    // Cancel threads and close pipes
    for (int i = 0; i < argc - 1; i++) {
        pthread_cancel(threads[i]);
        close(student_pipes[i][0]);
        close(student_pipes[i][1]);
    }

    return 0;
}

void *collect_haikus(void *arg) {
    int pipe_fd = *((int *)arg);
    char word[MAX_WORD_LENGTH];
    char haiku[MAX_WORD_LENGTH * (LINE_1_WORDS + LINE_2_WORDS + LINE_3_WORDS)] = "";
    char student_id[MAX_STUDENT_ID_LENGTH];

    // Receive student ID
    read(pipe_fd, student_id, MAX_STUDENT_ID_LENGTH);

    // Print received student ID for debugging
    printf("Received Student ID: %s\n", student_id);

    // Receive Haiku words and concatenate them
    int read_bytes;
    while ((read_bytes = read(pipe_fd, word, MAX_WORD_LENGTH)) > 0) {
        strcat(haiku, word);
        strcat(haiku, " ");
    }

    if (read_bytes == 0) {
        // End of input reached
        // Print received Haiku for debugging
        printf("Received Haiku: %s\n", haiku);

        // Log the received Haiku
        log_haiku(student_id, haiku);
    }

    pthread_exit(NULL);
}

void log_haiku(const char *student_id, const char *haiku) {
    // Get current time
    time_t raw_time;
    struct tm *time_info;
    char time_str[20]; // Format: HH:MM:SS
    time(&raw_time);
    time_info = localtime(&raw_time);
    strftime(time_str, sizeof(time_str), "%H:%M:%S", time_info);

    // Open log file in append mode
    FILE *logfile;
    pthread_mutex_lock(&mutex_logfile);
    logfile = fopen("haiku_log.txt", "a");
    if (logfile == NULL) {
        perror("Error: Could not open log file");
        pthread_mutex_unlock(&mutex_logfile);
        return;
    }

    // Write timestamp, student ID, and Haiku to log file
    fprintf(logfile, "[%s] Student ID: %s\n", time_str, student_id);
    fprintf(logfile, "%s\n", haiku);
    fprintf(logfile, "\n");

    // Close log file and release mutex
    fclose(logfile);
    pthread_mutex_unlock(&mutex_logfile);
}

void sigint_handler(int signum) {
    printf("\nReceived Ctrl+C signal. Exiting...\n");
    running = 0;
}
