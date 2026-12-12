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
#define SERV1 "192.168.1.44"
#define SERV2 "192.168.1.43"
#define PORT1 "4980"
#define PORT2 "4980"
#define CLIENT "192.168.1.45"
#define MYPORT "5000"
#define BACKLOG 10
#define MAXDATASIZE 100
int SEQ = 0;
