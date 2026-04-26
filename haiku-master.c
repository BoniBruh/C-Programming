#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <errno.h> // Include errno.h for error codes
#include <time.h>  // Include time.h for randomization
#include <signal.h> // Include signal.h for signal handling

#define MAX_DICTIONARY_WORDS 1000
#define MAX_WORD_LENGTH 100
#define MAX_STUDENTS 10
#define HAIKU_WORDS_COUNT 17

// Structure to hold information about each Haiku Student
typedef struct {
    int socket_desc;
} HaikuStudent;

// Structure to hold information about each Haiku Master
typedef struct {
    int port;
    char dictionary[MAX_DICTIONARY_WORDS][MAX_WORD_LENGTH];
    int word_lengths[MAX_DICTIONARY_WORDS];
    int num_words;
    int cooldown;
    pthread_t thread_id; // Add thread_id member for pthread
    HaikuStudent students[MAX_STUDENTS];
    int num_students;
    int socket_desc; // Added to store socket descriptor
} HaikuMaster;

HaikuMaster masters[MAX_STUDENTS];
int num_masters = 0;
int running = 1;

// Function to generate a random number between min and max (inclusive)
int random_number(int min, int max) {
    return min + rand() % (max - min + 1);
}

// Function prototypes
void *master_thread(void *arg);
void stop_master();
void *student_handler(void *socket_desc);
void start_master(int port, char *dictionary_file, int cooldown);
void cleanup();
void handle_shutdown(int signum);

int main() {
    // Register signal handler for SIGINT (Ctrl+C)
    signal(SIGINT, handle_shutdown);

    // Example usage
    start_master(5031, "dictionary.txt", 5);
    start_master(5032, "dictionary.txt", 3);

    printf("Haiku Master program running. Press Ctrl+C to stop.\n");

    // Wait indefinitely to keep the program running
    while (running) {
        sleep(1); // Adjust sleep time as needed
    }

    // Cleanup resources before exiting
    cleanup();

    return 0;
}

void start_master(int port, char *dictionary_file, int cooldown) {
    // Initialize random seed
    srand(time(NULL));

    // Initialize new Master
    HaikuMaster *master = &masters[num_masters];
    master->port = port;
    master->cooldown = cooldown;

    // Read dictionary file
    FILE *file = fopen(dictionary_file, "r");
    if (file == NULL) {
        fprintf(stderr, "Error: Unable to open dictionary file %s\n", dictionary_file);
        return;
    }
    char word[MAX_WORD_LENGTH];
    master->num_words = 0;
    while (fgets(word, MAX_WORD_LENGTH, file) != NULL) {
        word[strcspn(word, "\n")] = 0; // Remove newline character
        strcpy(master->dictionary[master->num_words], word);
        master->word_lengths[master->num_words] = strlen(word); // Store original word length
        master->num_words++;
    }
    fclose(file);

    // Start Master thread
    master->socket_desc = socket(AF_INET, SOCK_STREAM, 0);
    if (master->socket_desc == -1) {
        perror("Error: Could not create socket");
        return;
    }

    // Prepare the sockaddr_in structure
    struct sockaddr_in server;
    server.sin_family = AF_INET;
    server.sin_addr.s_addr = INADDR_ANY;
    server.sin_port = htons(master->port);

    // Bind
    if (bind(master->socket_desc, (struct sockaddr *)&server, sizeof(server)) < 0) {
        perror("Error: Bind failed");
        printf("Bind error code: %d\n", errno); // Print error code
        return;
    }
    printf("Bind done\n");

    // Listen
    listen(master->socket_desc, 3);

    // Start Master thread
    pthread_create(&(master->thread_id), NULL, master_thread, (void *)master);

    printf("Master started on port %d\n", port);

    num_masters++;
}

void stop_master() {
    running = 0;
}

void *master_thread(void *arg) {
    HaikuMaster *master = (HaikuMaster *)arg;

    // Implement Master logic here
    printf("Haiku Master running on port %d\n", master->port);

    // Accept and incoming connection
    printf("Waiting for incoming connections...\n");
    struct sockaddr_in client;
    int c = sizeof(struct sockaddr_in);
    int client_sock;
    while ((client_sock = accept(master->socket_desc, (struct sockaddr *)&client, (socklen_t *)&c))) {
        printf("Connection accepted\n");

        // Select 17 random words from the dictionary
        char haiku[HAIKU_WORDS_COUNT][MAX_WORD_LENGTH];
        for (int i = 0; i < HAIKU_WORDS_COUNT; i++) {
            int index = random_number(0, master->num_words - 1);
            strncpy(haiku[i], master->dictionary[index], master->word_lengths[index]); // Copy only original length
            haiku[i][master->word_lengths[index]] = '\0'; // Ensure null-terminated
        }

        // Send the words to the Student
        for (int i = 0; i < HAIKU_WORDS_COUNT; i++) {
            if (send(client_sock, haiku[i], strlen(haiku[i]), 0) < 0) {
                perror("Error: Send failed");
                break;
            }
            usleep(500000); // Sleep for 500 ms between each word
        }

        // Close the connection
        close(client_sock);
    }

    if (client_sock < 0) {
        perror("Error: Accept failed");
        return NULL;
    }

    return NULL;
}

void cleanup() {
    // Clean up resources
    for (int i = 0; i < num_masters; i++) {
        pthread_cancel(masters[i].thread_id); // Cancel thread
        close(masters[i].socket_desc); // Close socket
    }
}

void handle_shutdown(int signum) {
    printf("\nReceived termination signal. Shutting down...\n");
    running = 0;
}
