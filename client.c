#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <arpa/inet.h>

#define BUFFER_SIZE 512

void *receive_handler(void *sockfd_ptr) {
    int sockfd = *((int *)sockfd_ptr);
    char buffer[BUFFER_SIZE];
    while (1) {
        int bytes = recv(sockfd, buffer, sizeof(buffer), 0);
        if (bytes <= 0) break;
        buffer[bytes] = '\0';
        printf("%s", buffer);
    }
    return NULL;
}

int main(int argc, char *argv[]) {
    if (argc != 3) {
        fprintf(stderr, "Usage: %s <server_ip> <port>\n", argv[0]);
        exit(EXIT_FAILURE);
    }

    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        perror("Socket creation failed");
        exit(EXIT_FAILURE);
    }

    struct sockaddr_in serv_addr;
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(atoi(argv[2]));
    inet_pton(AF_INET, argv[1], &serv_addr.sin_addr);

    if (connect(sock, (struct sockaddr *)&serv_addr, sizeof(serv_addr)) < 0) {
        perror("Connection failed");
        exit(EXIT_FAILURE);
    }

    char username[32];
    printf("Enter username: ");
    scanf("%s", username);
    getchar(); // clear newline after scanf

    char reg[64];
    sprintf(reg, "REGISTER:%s", username);
    send(sock, reg, strlen(reg), 0);

    pthread_t recv_thread;
    pthread_create(&recv_thread, NULL, receive_handler, &sock);

    char msg[BUFFER_SIZE];
    while (1) {
        fgets(msg, sizeof(msg), stdin);
        if (strncmp(msg, "/exit", 5) == 0) {
            send(sock, "/exit", strlen("/exit"), 0);
            break;
        }
        send(sock, msg, strlen(msg), 0);
    }

    close(sock);
    return 0;
}
