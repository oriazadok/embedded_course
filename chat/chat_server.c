#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#include <signal.h>
#include <sys/epoll.h>

#define SOCK_NAME "/tmp/chat.sock"
#define MAX_CLIENTS 10
#define NAME_LEN    32
#define BUF_SIZE 256

typedef struct Client {
  int fd;
  char name[NAME_LEN];
} Client;

Client clients [MAX_CLIENTS];

int server_socket_fd;
int epfd;

void cleanup() {
  for (int i = 0; i < MAX_CLIENTS; i++) {
    if (clients[i].fd != -1) {
      close(clients[i].fd);
    }
  }
 
  close(server_socket_fd);
  close(epfd);
  unlink(SOCK_NAME);
  _exit(0);
}

void broadcast(int sender_fd, const char *msg) {
  for (int i = 0; i < MAX_CLIENTS; i++) {
    if (clients[i].fd != -1 &&
        clients[i].fd != sender_fd &&
        clients[i].name[0] != '\0') {
        write(clients[i].fd, msg, strlen(msg));
    }
  }
}

void handle_line(int i, char *line) {
  char msg[NAME_LEN + BUF_SIZE];

  if (clients[i].name[0] == '\0') {

      strncpy(clients[i].name, line, NAME_LEN - 1);
      clients[i].name[NAME_LEN - 1] = '\0';

      snprintf(msg, sizeof(msg), "Welcome, %s!\n", clients[i].name);
      write(clients[i].fd, msg, strlen(msg));

      snprintf(msg, sizeof(msg), "%s joined the chat\n", clients[i].name);
      broadcast(clients[i].fd, msg);

      printf("fd %d registered as %s\n", clients[i].fd, clients[i].name);
  } else {
      snprintf(msg, sizeof(msg), "%s: %s\n", clients[i].name, line);
      broadcast(clients[i].fd, msg);
  }
}

void remove_client(int i) {
  char msg[BUF_SIZE];
  snprintf(msg, sizeof(msg), "%s left the chat\n", clients[i].name);

  printf("Client fd %d disconnected\n", clients[i].fd);

  epoll_ctl(epfd, EPOLL_CTL_DEL, clients[i].fd, NULL);
  close(clients[i].fd);
  clients[i].fd = -1;
  clients[i].name[0] = '\0';

  broadcast(-1, msg);

}

int find_client(int fd) {
  for (int i = 0; i < MAX_CLIENTS; i++)
    if (clients[i].fd == fd) {
      return i;
    }
  return -1;
}

void handle_client(int fd) {
  int i = find_client(fd);
  if (i == -1) {
    return;
  }

  char buf[BUF_SIZE];
  int r = read(fd, buf, sizeof(buf) - 1);

  // Client closed connection
  if (r <= 0) {
    remove_client(i);
    return;
  }
  buf[r] = '\0';

  if (buf[r - 1] == '\n') {
    buf[r - 1] = '\0';
  }
  handle_line(i, buf);
}

void add_client(int fd) {
  for (int i = 0; i < MAX_CLIENTS; i++) {
    if (clients[i].fd == -1) {

      clients[i].fd = fd;
      clients[i].name[0] = '\0';

      struct epoll_event ev = {
        .events = EPOLLIN,
        .data.fd = fd,
      };
      epoll_ctl(epfd, EPOLL_CTL_ADD, fd, &ev);

      printf("New connection (fd %d)\n", fd);
      return;
    }
  }

  /* no free slot */
  const char *full = "Server is full, try later.\n";
  write(fd, full, strlen(full));
  close(fd);
  printf("Rejected connection: server full\n");
}

int main () {

  // remove socket 
  unlink(SOCK_NAME);

  // Signal handle
  struct sigaction sa;
  memset(&sa, 0, sizeof(sa));
  sa.sa_handler = cleanup;
  sigaction(SIGINT, &sa, NULL);
  sigaction(SIGTERM, &sa, NULL);


  struct sockaddr_un addr;
  memset(&addr, 0, sizeof(addr));
  addr.sun_family = AF_UNIX;
  strcpy (addr.sun_path, SOCK_NAME);

  // Reset fds
  for (int i = 0; i < MAX_CLIENTS; i++) {
    clients[i].fd = -1;
  }

  // Create socket 
  server_socket_fd = socket (AF_UNIX, SOCK_STREAM, 0);
  if (server_socket_fd < 0) {
    perror ("socket");
    exit (EXIT_FAILURE);
  }

  // Bind
  if (bind (server_socket_fd, (struct sockaddr*)&addr, sizeof(addr)) == -1) {
    perror ("bind");
    exit (EXIT_FAILURE);
  }

  // Listen
  if (listen(server_socket_fd, MAX_CLIENTS) == -1) {
    perror("listen");
    exit(1);
  }

  // Create epoll
  epfd = epoll_create1(0);

  // add server to epoll
  struct epoll_event ev = {
    .events = EPOLLIN,
    .data.fd = server_socket_fd,
  };
  epoll_ctl(epfd, EPOLL_CTL_ADD, server_socket_fd, &ev);

  printf("Chat server listening on %s\n", SOCK_NAME);

  struct epoll_event events[MAX_CLIENTS + 1];
  while (1) {
    int n = epoll_wait(epfd, events, MAX_CLIENTS + 1, -1);

    for (int k = 0; k < n; k++) {
      int fd = events[k].data.fd;

      if (fd == server_socket_fd) {
        int client_fd = accept(server_socket_fd, NULL, NULL);
        if (client_fd != -1) {
          add_client(client_fd);
        }
      } else {
        handle_client(fd);
      }
    }
  }

  return 0;
}
