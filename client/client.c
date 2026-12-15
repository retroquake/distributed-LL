#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netdb.h>
#include <arpa/inet.h>
#include <netinet/in.h>

int main(int argc, char *argv[]) {
    if (argc != 3) {
        printf("format: ./client <ip> <port>\n");
        return 1;
    }
    char *masterIP = argv[1];
    char *masterPort = argv[2];

    char input[50];
    char msg[50];
    int n, m;

    while (1) {
        printf("> ");
        fflush(stdout);
        if (fgets(input, sizeof(input), stdin) == NULL) break;
        //to cut the string after newline 
        input[strcspn(input, "\r\n")] = '\0';

        if (strcmp(input, "exit") == 0) break;

        int len;
        if (sscanf(input, "insert %d", &n) == 1) {
            len = snprintf(msg, sizeof(msg), "ADD %d\n", n);
        } else if (strcmp(input, "view1") == 0) {
            len = snprintf(msg, sizeof(msg), "DS1\n");
        } else if (strcmp(input, "view2") == 0) {
            len = snprintf(msg, sizeof(msg), "DS2\n");
        } else if (strcmp(input, "viewall") == 0) {
            len = snprintf(msg, sizeof(msg), "DSP\n");
        } else if (sscanf(input, "migrate %d %d", &n, &m) == 2) {
            if ((n != 1 && n != 2) || (m != 1 && m != 2) || n == m) {
                printf("migrate: use 'migrate 1 2' or 'migrate 2 1'\n");
                continue;
            }
            len = snprintf(msg, sizeof(msg), "MGR %d %d\n", n, m);
        } else {
            printf("Following commands can be entered:\n");
            printf("1. insert <val>\n");
            printf("2. view1\n");
            printf("3. view2\n");
            printf("4. viewall\n");
            printf("5. migrate <n> <m> : to migrate from server n to m\n");
            printf("6. exit\n");
            continue;
        }

        struct addrinfo hints, *res, *p;
        memset(&hints, 0, sizeof(hints));
        hints.ai_family = AF_INET;
        hints.ai_socktype = SOCK_STREAM;

        int rv = getaddrinfo(masterIP, masterPort, &hints, &res);
        if (rv != 0) {
            fprintf(stderr, "gai error: %s\n", gai_strerror(rv));
            return 1;
        }

        int fd = -1;
        for (p = res; p != NULL; p = p->ai_next) {
            fd = socket(p->ai_family, p->ai_socktype, p->ai_protocol);
            if (fd == -1) continue;
            if (connect(fd, p->ai_addr, p->ai_addrlen) == 0) break;
            close(fd);
            fd = -1;
        }
        freeaddrinfo(res);
        if (fd < 0) {
            perror("client: connect");
            continue;
        }

        if (send(fd, msg, len, 0) == -1) {
            perror("send");
            close(fd);
            continue;
        }

        char buf[512];
        ssize_t r;
        while ((r = recv(fd, buf, sizeof(buf) - 1, 0)) > 0) {
            buf[r] = '\0';
            printf("%s", buf);
        }
        close(fd);
    }
    return 0;
}