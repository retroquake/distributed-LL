#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <signal.h>
#include <netdb.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#define BACKLOG 10
#define MAXDATASIZE 100
char *PORT;

struct node {
    int val;
    int seq;
    struct node *next;
};
struct node* HEAD = NULL;

struct node *createLinkedListNode(int val, int seq) {
    struct node *newNode = (struct node *)malloc(sizeof(struct node));
    if (newNode == NULL) {
        fprintf(stderr, "malloc error: Node allocation failed.\n");
        return NULL;
    }

    newNode->val = val;
    newNode->seq = seq;
    newNode->next = NULL;
    return newNode;
}

int checkStartNode() {
    if (HEAD == NULL)
        return 0;
    return 1;
}

int insertLinkedListNode(int val, int seq) {
    struct node *n = createLinkedListNode(val, seq);
    if (n == NULL) {
        return 1;
    }

    if (HEAD == NULL || HEAD->seq > seq) {
        n->next = HEAD;
        HEAD = n;
        return 0;
    }

    struct node *curr = HEAD;
    while (curr->next != NULL && curr->next->seq < seq) {
        curr = curr->next;
    }
    n->next = curr->next;
    curr->next = n;
    return 0;
}

void displayLinkedList(char buf[], int buflen) {
    buf[0] = '\0';
    int len = 0;
    struct node *curr = HEAD;
    while (len + 24 < buflen && curr != NULL) {
        int val = curr->val;
        int seq = curr->seq;
        len += snprintf(buf + len, buflen - len, "%d:%d ", seq, val);
        curr = curr->next;
    }

    if (len > 0) {
        buf[len - 1] = '\n';
    }
}

void clearLinkedList() {
    struct node *curr = HEAD;
    while (curr != NULL) {
        struct node *next = curr->next;
        free(curr);
        curr = next;
    }
    HEAD = NULL;
}

int readLine(int fd, char *buf, int size) {
    int total = 0;
    while (total < size) {
        int n = recv(fd, buf + total, size - total, 0);
        if (n == -1) perror("Server: recv");
        if (n <= 0) break;
        total += n;
        buf[total] = '\0';
        if (strchr(buf, '\n') != NULL) {
            break;
        }
    }
    buf[total] = '\0';
    return total;
}

void processCommand(int sockfd, char buf[]) {
    if (buf[0] == '\0') {
        return;
    }
    char opcode[8];
    if (sscanf(buf, "%7s", opcode) != 1) {
        char *err = "ERR: Invalid opcode\n";
        send(sockfd, err, strlen(err), 0);
        return;
    }

    if (strcmp(opcode, "ADD") == 0) {
        int seq, val;
        if (sscanf(buf, "ADD %d %d", &seq, &val) == 2) {
            if (insertLinkedListNode(val, seq) == 1) {
                char *err = "ERR: node could not be inserted\n";
                send(sockfd, err, strlen(err), 0);
                return;
            }
            else {
                char *msg = "OK\n";
                send(sockfd, msg, strlen(msg), 0);
            }
        }
        else {
            char *err = "ERR: Invalid instruction\n";
            send(sockfd, err, strlen(err), 0);
            return;
        }
    }
    else if (strcmp(opcode, "CHK") == 0) {
        char *msg;
        if (checkStartNode() == 0) {
            msg = "0\n";
        }
        else {
            msg = "1\n";
        }
        send(sockfd, msg, strlen(msg), 0);
    }
    else if (strcmp(opcode, "DSP") == 0) {
        char out[2048];
        displayLinkedList(out, sizeof(out));
        if (strlen(out) == 0) {
            strcpy(out, "EMPTY\n");
        }
        send(sockfd, out, strlen(out), 0);
    }
    else if (strcmp(opcode, "CLR") == 0) {
        clearLinkedList();
        char *msg = "CLEAR\n";
        send(sockfd, msg, strlen(msg), 0);
    }
    else {
        char *err = "ERR: Invalid opcode\n";
        send(sockfd, err, strlen(err), 0);
    }
}

int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <port>\n", argv[0]);
        return 1;
    }
    PORT = argv[1];
    signal(SIGPIPE, SIG_IGN);

    struct addrinfo hints, *p, *servinfo;
    int sockfd, yes = 1;

    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_PASSIVE;

    int rv = 0;
    if ((rv = getaddrinfo(NULL, PORT, &hints, &servinfo)) != 0) {
        fprintf(stderr, "gai error: %s\n", gai_strerror(rv));
        return 1;
    }

    for (p = servinfo; p != NULL; p = p->ai_next) {
        if ((sockfd = socket(p->ai_family, p->ai_socktype, p->ai_protocol)) == -1) {
            perror("server: socket");
            continue;
        }

        if (setsockopt(sockfd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes)) == -1) {
            perror("Server: setsockopt");
            exit(1);
        }

        if(bind(sockfd, p->ai_addr, p->ai_addrlen) == -1) {
            perror("server: bind");
            close(sockfd);
            continue;
        }

        break;
    }
    freeaddrinfo(servinfo);

    if (p == NULL) {
        fprintf(stderr, "Server: Failed to bind\n");
        exit(1);
    }

    if (listen(sockfd, BACKLOG) == -1) {
        perror("Server: listen");
        exit(1);
    }

    struct sockaddr_storage their_addr;
    char buf[MAXDATASIZE];
    int new_fd, numbytes;
    socklen_t sin_size;
    while (1) {
        sin_size = sizeof(their_addr);
        new_fd = accept(sockfd, (struct sockaddr *)&their_addr, &sin_size);
        if (new_fd == -1) {
            perror("Server: accept");
            continue;
        }

        if ((numbytes = readLine(new_fd, buf, MAXDATASIZE - 1)) == 0) {
            close(new_fd);
            continue;
        }
        processCommand(new_fd, buf);
        close(new_fd);
    }
}
