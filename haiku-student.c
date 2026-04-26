#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/socket.h>
#include <arpa/inet.h>

#define MAX_WORD_LENGTH 100
#define LINE_1_WORDS 5
#define LINE_2_WORDS 7
#define LINE_3_WORDS 5

// Global array to store received words
char received_words[LINE_1_WORDS + LINE_2_WORDS + LINE_3_WORDS][MAX_WORD_LENGTH];
int words_received = 0;

// Function prototypes
void *listen_master(void *arg);
void stop_student();

// Mutex for thread-safe access to the running flag and word storage
pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;

int main(int argc, char *argv[]) {
    if (argc < 3) {
        fprintf(stderr, "Usage: %s <hostname> <port1> [<port2> ...]\n", argv[0]);
        return 1;
    }

    // Parse command line arguments
    char *hostname = argv[1];
    pthread_t threads[argc - 2];
    for (int i = 2; i < argc; i++) {
        if (pthread_create(&threads[i - 2], NULL, listen_master, (void *)argv[i]) != 0) {
            perror("Error: Thread creation failed");
            return 1;
        }
    }

    // Wait for user input to stop the client
    printf("Press Enter to stop the Student...\n");
    getchar();

    // Stop the Student
    stop_student();

    // Join threads
    for (int i = 0; i < argc - 2; i++) {
        pthread_join(threads[i], NULL);
    }

    return 0;
}

void *listen_master(void *arg) {
    char *port_str = (char *)arg;
    int port = atoi(port_str);
    int sock;
    struct sockaddr_in server;
    char word[MAX_WORD_LENGTH];

    // Create socket
    sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock == -1) {
        perror("Error: Could not create socket");
        return NULL;
    }

    // Prepare the sockaddr_in structure
    server.sin_addr.s_addr = inet_addr("127.0.0.1"); // Loopback address
    server.sin_family = AF_INET;
    server.sin_port = htons(port);

    // Connect to Master
    if (connect(sock, (struct sockaddr *)&server, sizeof(server)) < 0) {
        perror("Error: Connection failed");
        close(sock);
        return NULL;
    }

    // Receive words from Master and store them
    while (words_received < LINE_1_WORDS + LINE_2_WORDS + LINE_3_WORDS) {
        // Receive word from Master
        if (recv(sock, word, MAX_WORD_LENGTH, 0) < 0) {
            perror("Error: Receive failed");
            break;
        }

        // Store the word
        pthread_mutex_lock(&mutex);
        strcpy(received_words[words_received], word);
        words_received++;
        pthread_mutex_unlock(&mutex);

        // Print Haikus line by line
        if (words_received == LINE_1_WORDS) {
            printf("Haiku Line 1: ");
            for (int i = 0; i < LINE_1_WORDS; i++) {
                printf("%s ", received_words[i]);
            }
            printf("\n");
        } else if (words_received == LINE_1_WORDS + LINE_2_WORDS) {
            printf("\nHaiku Line 2: ");
            for (int i = LINE_1_WORDS; i < LINE_1_WORDS + LINE_2_WORDS; i++) {
                printf("%s ", received_words[i]);
            }
            printf("\n");
        } else if (words_received == LINE_1_WORDS + LINE_2_WORDS + LINE_3_WORDS) {
            printf("\nHaiku Line 3: ");
            for (int i = LINE_1_WORDS + LINE_2_WORDS; i < LINE_1_WORDS + LINE_2_WORDS + LINE_3_WORDS; i++) {
                printf("%s ", received_words[i]);
            }
            printf("\n");
        }
    }

    // Close the socket
    close(sock);

    return NULL;
}

void stop_student() {
    // Print a message
    printf("Stopping Student...\n");
}
