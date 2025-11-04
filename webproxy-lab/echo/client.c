#include "csapp.h"

int main(int argc, char** argv) {
  int clientfd;
  char *host, *port, buf[MAXLINE];
  rio_t rio;

  if (argc != 3) {
    fprintf(stderr, "usage: %s <host> <port>\n", argv[0]);
    exit(0);
  }
  host = argv[1];
  port = argv[2];

  clientfd = Open_clientfd(host, port);
  Rio_readinitb(&rio, clientfd);  // rio 구조체를 소켓에 연결

  // 사용자 입력이 있으면
  while (Fgets(buf, MAXLINE, stdin) != NULL) {
    Rio_writen(clientfd, buf, strlen(buf));  // 서버에 전송
    Rio_readlineb(&rio, buf, MAXLINE);       // 서버 응답 받기
    Fputs(buf, stdout);                      // 클라이언트 콘솔에 출력
  }
  Close(clientfd);
  exit(0);
}