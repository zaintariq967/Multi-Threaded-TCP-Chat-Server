#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <arpa/inet.h>

#define PORT 8080
#define MAX_CLIENTS 100

typedef struct {
    int sockfd;
    char username[32];
    pthread_t thread;
} Client;

Client clients[MAX_CLIENTS];
int client_count = 0;
pthread_mutex_t clients_mutex = PTHREAD_MUTEX_INITIALIZER;

void send_to_all(char *message, int exclude_sock) {
    pthread_mutex_lock(&clients_mutex);
    for (int i = 0; i < client_count; i++) {
        if (clients[i].sockfd != exclude_sock) {
            send(clients[i].sockfd, message, strlen(message), 0);
        }
    }
    pthread_mutex_unlock(&clients_mutex);
}

void send_private(char *receiver, char *message, char *sender) {
    char msg[256];
    sprintf(msg, "FROM:%s: %s\n", sender, message);
    int found = 0;

    pthread_mutex_lock(&clients_mutex);
    for (int i = 0; i < client_count; i++) {
        if (strcmp(clients[i].username, receiver) == 0) {
            send(clients[i].sockfd, msg, strlen(msg), 0);
            found = 1;
            break;
        }
    }
    pthread_mutex_unlock(&clients_mutex);

    if (!found) {
        char error[] = "ERROR: User not found\n";
        pthread_mutex_lock(&clients_mutex);
        for (int i = 0; i < client_count; i++) {
            if (strcmp(clients[i].username, sender) == 0) {
                send(clients[i].sockfd, error, strlen(error), 0);
                break;
            }
        }
        pthread_mutex_unlock(&clients_mutex);
    }
}

void *handle_client(void *arg) {
    Client *cli = (Client *)arg;
    char buffer[512];
    char welcome_msg[64];
    sprintf(welcome_msg, "SERVER: Welcome, %s\n", cli->username);
    send(cli->sockfd, welcome_msg, strlen(welcome_msg), 0);

    while (1) {
        memset(buffer, 0, sizeof(buffer));
        int nbytes = recv(cli->sockfd, buffer, sizeof(buffer), 0);
        if (nbytes <= 0) break;

        buffer[strcspn(buffer, "\n")] = 0;

        if (strncmp(buffer, "/list", 5) == 0) {
            char list[512] = "SERVER: Connected users: ";
            pthread_mutex_lock(&clients_mutex);
            for (int i = 0; i < client_count; i++) {
                strcat(list, clients[i].username);
                if (i != client_count - 1) strcat(list, ", ");
            }
            pthread_mutex_unlock(&clients_mutex);
            strcat(list, "\n");
            send(cli->sockfd, list, strlen(list), 0);
        } else if (strncmp(buffer, "/msg ", 5) == 0) {
            char *receiver = strtok(buffer + 5, " ");
            char *msg = strtok(NULL, "");
            if (receiver && msg) send_private(receiver, msg, cli->username);
        } else if (strncmp(buffer, "/all ", 5) == 0) {
            char msg[512];
            sprintf(msg, "BROADCAST:%s: %s\n", cli->username, buffer + 5);
            send_to_all(msg, cli->sockfd);
        } else if (strcmp(buffer, "/exit") == 0) {
            break;
        } else {
            char err[] = "ERROR: Invalid command\n";
            send(cli->sockfd, err, strlen(err), 0);
        }
    }

    close(cli->sockfd);

    pthread_mutex_lock(&clients_mutex);
    for (int i = 0; i < client_count; i++) {
        if (clients[i].sockfd == cli->sockfd) {
            for (int j = i; j < client_count - 1; j++)
                clients[j] = clients[j + 1];
            break;
        }
    }
    client_count--;
    pthread_mutex_unlock(&clients_mutex);

    char bye_msg[64];
    sprintf(bye_msg, "SERVER: Goodbye, %s\n", cli->username);
    send(cli->sockfd, bye_msg, strlen(bye_msg), 0);

    return NULL;
}

int main() {
    int server_sock = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in server_addr = {AF_INET, htons(PORT), INADDR_ANY};

    bind(server_sock, (struct sockaddr *)&server_addr, sizeof(server_addr));
    listen(server_sock, MAX_CLIENTS);

    printf("Server listening on port %d...\n", PORT);

    while (1) {
        struct sockaddr_in client_addr;
        socklen_t len = sizeof(client_addr);
        int client_sock = accept(server_sock, (struct sockaddr *)&client_addr, &len);

        char reg_buf[64];
        recv(client_sock, reg_buf, sizeof(reg_buf), 0);
        if (strncmp(reg_buf, "REGISTER:", 9) != 0) {
            char err[] = "ERROR: Invalid registration\n";
            send(client_sock, err, strlen(err), 0);
            close(client_sock);
            continue;
        }

        Client cli;
        cli.sockfd = client_sock;
        sscanf(reg_buf + 9, "%s", cli.username);

        pthread_mutex_lock(&clients_mutex);
        clients[client_count++] = cli;
        pthread_mutex_unlock(&clients_mutex);

        pthread_create(&clients[client_count - 1].thread, NULL, handle_client, &clients[client_count - 1]);
    }

    close(server_sock);
    return 0;
}
