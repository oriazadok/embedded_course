#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/epoll.h>
#include <readline/readline.h>

#define SOCK_NAME "/tmp/chat.sock"
#define BUF_SIZE  256

int client_socket_fd;
int running = 1;

void on_line(char *line) {
  if (line == NULL || strcmp(line, "/quit") == 0) {
    running = 0;
  } else if (line[0] != '\0') {
    char msg[BUF_SIZE];
    int len = snprintf(msg, sizeof(msg), "%s\n", line);
    write(client_socket_fd, msg, len);
  }
  free(line);
}

int main(int argc, char *argv[]) {

  if (argc != 2) {
    printf("Usage: %s <username>\n", argv[0]);
    exit(1);
  }
  char *username = argv[1];

  client_socket_fd = socket (AF_UNIX, SOCK_STREAM, 0);
  if(client_socket_fd == -1) {
    perror("socket");
    exit(1);
  }
  
  struct sockaddr_un addr;
  memset(&addr, 0, sizeof(addr));
  addr.sun_family = AF_UNIX;
  strcpy (addr.sun_path, SOCK_NAME);

  if (connect(client_socket_fd, (struct sockaddr *)&addr, sizeof(addr)) == -1) {
    perror("connect");
    exit(1);
  }

  // Send name first
  char name[BUF_SIZE];
  int len = snprintf(name, sizeof(name), "%s\n", username);
  write(client_socket_fd, name, len);

  int epfd = epoll_create1(0);

  struct epoll_event ev = {
    .events = EPOLLIN,
    .data.fd = 0,
  };
  epoll_ctl(epfd, EPOLL_CTL_ADD, 0, &ev);

  ev.data.fd = client_socket_fd;
  epoll_ctl(epfd, EPOLL_CTL_ADD, client_socket_fd, &ev);

  printf("Connected as %s. Type /quit to exit.\n", username);

  // readline: shows "> " and calls on_line() for every full line
  rl_callback_handler_install("> ", on_line);

  struct epoll_event events[2];
  char buf[BUF_SIZE];

  while (running) {
    int n = epoll_wait(epfd, events, 2, -1);

    for (int k = 0; k < n && running; k++) {
      int fd = events[k].data.fd;

      if (fd == 0) {
        // a key was pressed: readline handles it
        rl_callback_read_char();
      }
      else if (fd == client_socket_fd) {

        int r = read(client_socket_fd, buf, sizeof(buf) - 1);
        if (r <= 0) {
          printf("\r\033[KServer disconnected.\n");
          running = 0;
          break;
        }
        buf[r] = '\0';

        // erase the prompt line, print the message,
        // then redraw "> " + whatever the user was typing
        printf("\r\033[K%s", buf);
        rl_on_new_line();
        rl_redisplay();
      }
    }
  }

  rl_callback_handler_remove();   // restore the terminal to normal
  printf("Bye!\n");

  close(epfd);
  close(client_socket_fd);
  return 0;
}