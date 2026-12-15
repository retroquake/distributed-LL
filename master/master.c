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
char *MYPORT, *SERV1, *SERV2, *PORT1, *PORT2;
int SEQ = 0;

void Init(int argc, char *argv[]) {
    MYPORT = argv[1];
    SERV1 = argv[2];
    PORT1 = argv[3];
    SERV2 = argv[4];
    PORT2 = argv[5];
}

int connectToServ(char *host, char *port) {
    struct addrinfo hints, *p, *servinfo;
    int rv;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;

    if ((rv = getaddrinfo(host, port, &hints, &servinfo)) != 0) {
        fprintf(stderr, "gai error: %s\n", gai_strerror(rv));
        return -1;
    }

    int sockfd;
    for (p = servinfo; p != NULL; p = p->ai_next) {
        if ((sockfd = socket(p->ai_family, p->ai_socktype, p->ai_protocol)) == -1) {
            perror("Master: socket");
            continue;
        }

        if (connect(sockfd, p->ai_addr, p->ai_addrlen) == -1) {
            close(sockfd);
            perror("Master: connect");
            continue;
        }

        break;
    }
    freeaddrinfo(servinfo);

    if (p == NULL) {
        fprintf(stderr, "Error: failed to connect\n");
        return -1;
    }

    return sockfd;
}

int addToList(char *host, char *port, int seq, int val) {
    int fd = -1;
    if (host != NULL) {
        fd = connectToServ(host, port);
    }
    else if (val % 2 == 0) {
        fd = connectToServ(SERV1, PORT1);
    }
    else {
        fd = connectToServ(SERV2, PORT2);
    }

    if (fd == -1) {
        return -1;
    }
    
    char msg[256];
    int sq = (seq == -1) ? SEQ + 1 : seq;
    snprintf(msg, sizeof(msg), "ADD %d %d\n", sq, val);
    char buf[256];
    int numbytes;
    if (send(fd, msg, strlen(msg), 0) == -1) {
        close(fd);
        return -1;
    }
    else if ((numbytes = recv(fd, buf, sizeof(buf) - 1, 0)) <= 0) {
        close(fd);
        return -1;
    }
    else {
        buf[numbytes] = '\0';
    }

    if (strcmp(buf, "OK\n") != 0) {
        close(fd);
        return -1;
    }

    close(fd);
    if (seq == -1)
        SEQ++;
    return 0;
}

int readLine(int fd, char *buf, int size) {
    int total = 0;
    while (total < size) {
        int n = recv(fd, buf + total, size - total, 0);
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

int displayServList(char *host, char *port, char buf[], int buflen) {
    int fd;
    if ((fd = connectToServ(host, port)) == -1) {
        return -1;
    }

    char list[2048];
    char *cmd = "DSP\n";
    if (send(fd, cmd, strlen(cmd), 0) == -1) {
        close(fd);
        return -1;
    }

    if (readLine(fd, list, sizeof(list) - 1) == 0) {
        close(fd);
        return -1;
    }

    char *p = list;
    int len = 0;
    int seq, val, u;
    while (len + 13 < buflen && sscanf(p, "%d:%d%n", &seq, &val, &u) == 2) {
        len += snprintf(buf + len, buflen - len, "%d ", val);
        p += u;
    }

    if (len > 0)
        buf[len - 1] = '\n';
    else
        snprintf(buf, buflen, "EMPTY\n");

    close(fd);
    return 0;
}

int displayList(char buf[], int buflen) {
    int fd1, fd2;
    if ((fd1 = connectToServ(SERV1, PORT1)) == -1) {
        return -1;
    }
    if ((fd2 = connectToServ(SERV2, PORT2)) == -1) {
        close(fd1);
        return -1;
    }

    char buf1[2048], buf2[2048];
    char *cmd = "DSP\n";
    if (send(fd1, cmd, strlen(cmd), 0) == -1) {
        close(fd1);
        close(fd2);
        return -1;
    }
    if (send(fd2, cmd, strlen(cmd), 0) == -1) {
        close(fd1);
        close(fd2);
        return -1;
    }

    if (readLine(fd1, buf1, sizeof(buf1) - 1) == 0) {
        close(fd1);
        close(fd2);
        return -1;
    }
    if (readLine(fd2, buf2, sizeof(buf2) - 1) == 0) {
        close(fd1);
        close(fd2);
        return -1;
    }

    const char *p1 = buf1, *p2 = buf2;
    int seq1, val1, u1 = 0, seq2, val2, u2 = 0;
    int have1 = (sscanf(p1, "%d:%d%n", &seq1, &val1, &u1) == 2);
    int have2 = (sscanf(p2, "%d:%d%n", &seq2, &val2, &u2) == 2);

    int len = 0;
    while (have1 || have2) {
        if (len + 13 > buflen) break;

        if (have1 && (!have2 || seq1 <= seq2)) {
            len += snprintf(buf + len, buflen - len, "%d ", val1);
            p1 += u1;
            have1 = (sscanf(p1, "%d:%d%n", &seq1, &val1, &u1) == 2);
        }
        else {
            len += snprintf(buf + len, buflen - len, "%d ", val2);
            p2 += u2;
            have2 = (sscanf(p2, "%d:%d%n", &seq2, &val2, &u2) == 2);
        }
    }

    if (len > 0)
        buf[len - 1] = '\n';
    else
        snprintf(buf, buflen, "EMPTY\n");

    close(fd1);
    close(fd2);
    return 0;
}

int clearLinkedList(char *host, char *port) {
    int fd = connectToServ(host, port);
    if (fd == -1) {
        return -1;
    }
    send(fd, "CLR\n", 4, 0);
    char response[256];
    if (readLine(fd, response, sizeof(response) - 1) == 0) {
        close(fd);
        return -1;
    }

    if (strcmp(response, "CLEAR\n") != 0) {
        close(fd);
        return -1;
    }

    close(fd);
    return 0;
}

int migrateLinkedList(int x, int y) {
    if (x == y || x < 1 || x > 2 || y < 1 || y > 2) {
        return -1;
    }

    char *servx = (x == 1) ? SERV1 : SERV2;
    char *servy = (y == 1) ? SERV1 : SERV2;
    char *portx = (x == 1) ? PORT1 : PORT2;
    char *porty = (y == 1) ? PORT1 : PORT2;
    int fdx;
    if ((fdx = connectToServ(servx, portx)) == -1) {
        return -1;
    }

    char listX[2048];
    if (send(fdx, "DSP\n", 4, 0) == -1) {
        close(fdx);
        return -1;
    }
    if (readLine(fdx, listX, sizeof(listX) - 1) == 0) {
        close(fdx);
        return -1;
    }
    close(fdx);
    if (strcmp(listX, "EMPTY\n") == 0) {
        return 0;
    }
    char *c;
    if ((c =strchr(listX, '\n')) != NULL) {
        *c = ' ';
    }

    int seq, val, u, used = 0, items = 0;
    while (sscanf(listX + used, "%d:%d%n", &seq, &val, &u) == 2) {
        if (addToList(servy, porty, seq, val) == -1) {
            return -1;
        }
        used += u;
        items++;
    }

    if (items == 0) {
        return -1;
    }

    if (clearLinkedList(servx, portx) == -1) {
        return -1;
    }
    
    return items;
}

void processCommand(int sockfd, char buf[]) {
    if (buf[0] == '\0') {
        return;
    }
    char opcode[8];
    if (sscanf(buf, "%7s", opcode) != 1) {
        char *err = "Error: Invalid command\n";
        send(sockfd, err, strlen(err), 0);
        return;
    }

    if (strcmp(opcode, "ADD") == 0) {
        int val;
        if (sscanf(buf, "ADD %d", &val) == 1) {
            char *msg = "Added successfully\n";
            if (addToList(NULL, NULL, -1, val) == -1) {
                msg = "Error: Value could not be added\n";
            }
            send(sockfd, msg, strlen(msg), 0);
        }
        else {
            char *err = "Error: Invalid instruction\n";
            send(sockfd, err, strlen(err), 0);
        }
    }
    else if (strcmp(opcode, "DS1") == 0) {
        char out[2048];
        if (displayServList(SERV1, PORT1, out, sizeof(out)) == -1) {
            fprintf(stderr, "displayServList failure\n");
            strcpy(out, "ERROR\n");
        }
        send(sockfd, out, strlen(out), 0);
    }
    else if (strcmp(opcode, "DS2") == 0) {
        char out[2048];
        if (displayServList(SERV2, PORT2, out, sizeof(out)) == -1) {
            fprintf(stderr, "displayServList failure\n");
            strcpy(out, "ERROR\n");
        }
        send(sockfd, out, strlen(out), 0);
    }
    else if (strcmp(opcode, "DSP") == 0) {
        char out[2048];
        if (displayList(out, sizeof(out)) == -1) {
            fprintf(stderr, "displayList failure\n");
            strcpy(out, "ERROR\n");
        }
        send(sockfd, out, strlen(out), 0);
    }
    else if (strcmp(opcode, "MGR") == 0) {
        int x, y;
        char *msg;
        char rep[64];
        if (sscanf(buf, "MGR %d %d", &x, &y) == 2) {
            int rv;
            if ((rv = migrateLinkedList(x, y)) == -1) {
                msg = "ERROR: could not migrate\n";
                fprintf(stderr, "Could not migrate\n");
            }
            else if (rv == 0) {
                msg = "Nothing to migrate\n";
            }
            else {
                snprintf(rep, sizeof(rep), "Successfully migrated %d items\n", rv);
                msg = rep;
            }
            send(sockfd, msg, strlen(msg), 0);
        }
        else {
            msg = "ERROR: Invalid syntax\n";
            send(sockfd, msg, strlen(msg), 0);
        }
    }
    else {
        char *err = "Error: Invalid opcode\n";
        send(sockfd, err, strlen(err), 0);
    }
}

int main(int argc, char *argv[]) {
    if (argc != 6) {
        fprintf(stderr, "Usage: %s <port> <serv1-ip> <serv1-port> <serv2-ip> <serv2-port>\n", argv[0]);
        return 1;
    }
    Init(argc, argv);

    signal(SIGPIPE, SIG_IGN);
    struct addrinfo hints, *p, *servinfo;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_PASSIVE;

    int rv;
    if ((rv = getaddrinfo(NULL, MYPORT, &hints, &servinfo)) != 0) {
        fprintf(stderr, "gai error: %s\n", gai_strerror(rv));
        return -1;
    }

    int sockfd, yes = 1;
    for (p = servinfo; p != NULL; p = p->ai_next) {
        if ((sockfd = socket(p->ai_family, p->ai_socktype, p->ai_protocol)) == -1) {
            perror("Master: socket");
            continue;
        }

        if (setsockopt(sockfd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes)) == -1) {
            perror("Master: setsockopt");
            exit(1);
        }

        if (bind(sockfd, p->ai_addr, p->ai_addrlen) == -1) {
            close(sockfd);
            perror("Master: bind");
            continue;
        }

        break;
    }
    freeaddrinfo(servinfo);

    if (p == NULL) {
        fprintf(stderr, "Master: Failed to bind\n");
        exit(1);
    }

    if (listen(sockfd, BACKLOG) == -1) {
        perror("Master: listen");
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
            perror("Master: accept");
            continue;
        }

        if ((numbytes = recv(new_fd, buf, MAXDATASIZE - 1, 0)) == -1) {
            perror("Master: recv");
            close(new_fd);
            continue;
        }

        buf[numbytes] = '\0';
        processCommand(new_fd, buf);
        close(new_fd);
    }
}
