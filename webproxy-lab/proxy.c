#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "csapp.h"

int evict_lru();
int read_cache(char* uri, char* buf);
void write_cache(char* uri, char* obj, int size);
void* thread(void* vargp);
void doit(int fd);
void parse_uri(char* uri, char* hostname, char* port, char* path);
void read_requesthdrs(rio_t* rio, char* buf, int fd, char* hostname,
                      char* port);
void client_error(int fd, char* cause, char* errnum, char* shortmsg,
                  char* longmsg);

/* Recommended max cache and object sizes */
#define MAX_CACHE_SIZE 1049000  // 넘어가면 캐시 정리
#define MAX_OBJECT_SIZE 102400  // 넘어가는 콘텐츠는 캐시 대상 x

#define CACHE_BLOCK_COUNT 10  // 1MB 캐싱

/* You won't lose style points for including this long line in your code */
static const char* user_agent_hdr =
    "User-Agent: Mozilla/5.0 (X11; Linux x86_64; rv:10.0.3) Gecko/20120305 "
    "Firefox/10.0.3\r\n";

/*
TODO: proxy -> caching -> 병렬 처리

캐싱
- 요청 병합
- 캐시 무효화
  - 정적 콘텐츠: TTL 기반 무효화
    - html 파일: 5초 TTL
    - 이미지 파일: 파일 이름에 버전 명시
  - cgi: 이벤트 + LRU 기반 무효화. 일정 메모리 공간을 cgi를 위해 남겨두기.
- 에러 핸들링
- 캐시 통계 수집
  - 캐시 적중률
  - 지연 시간
  - 처리량
  - 캐시 크기
  - 캐시 미스율

캐시 적중률을 높이기 위한 전략은?
프록시에 과부하된 트래픽이 들어오면? 프록시 또는 tiny가 뻗거나
죽으면 어떻게 해?
*/
int main(int argc, char** argv) {
  int listenfd, connfd;
  char hostname[MAXLINE], port[MAXLINE];
  socklen_t clientlen;
  struct sockaddr_storage clientaddr;

  /* Check args */
  if (argc != 2) {
    fprintf(stderr, "usage: %s <port>\n", argv[0]);
    exit(1);
  }

  listenfd = Open_listenfd(argv[1]);

  cache_init();

  while (1) {
    // 연결 요청 받기
    clientlen = sizeof(clientaddr);
    connfd = Accept(listenfd, (SA*)&clientaddr, &clientlen);
    Getnameinfo((SA*)&clientaddr, clientlen, hostname, MAXLINE, port, MAXLINE,
                0);
    printf("Accepted connection from (%s, %s)\n", hostname, port);
    doit(connfd);
    Close(connfd);
    // 쓰레드 생성해서 작업 할당
  }
  return 0;
}

void* thread(void* vargp) {
  // 스레드를 detach 상태로 변경
  // doit 호출
  // 소켓 연결 정리

  return NULL;
}

void doit(int client_fd) {
  char request_buf[MAXLINE], client_method[MAXLINE], client_uri[MAXLINE],
      client_version[MAXLINE];
  char client_hostname[MAXLINE], client_port[10], client_path[MAXLINE];
  rio_t client_rio, server_rio;

  /* client 요청 수신 */
  Rio_readinitb(&client_rio, client_fd);
  if (!Rio_readlineb(&client_rio, request_buf, MAXLINE)) return;
  printf("Request headers:\n  %s\n", request_buf);
  sscanf(request_buf, "%s %s %s", client_method, client_uri, client_version);

  // 지원하지 않는 method로 요청하면 예외 처리
  if (strcasecmp(client_method, "GET")) {
    client_error(client_fd, client_method, "501", "Not Implemented",
                 "The Server does not implement this method");
    return;
  }
  parse_uri(client_uri, client_hostname, client_port, client_path);

  // 구현의 복잡성을 줄이기 위해 HTTP 버전 1.0으로 고정
  sprintf(request_buf, "%s %s %s\r\n", client_method, client_path, "HTTP/1.0");

  // 캐시되었는지 확인
  char cache_buf[MAX_OBJECT_SIZE];
  int cache_size = read_cache(client_uri, cache_buf);
  if (cache_size > 0) {
    Rio_writen(client_fd, cache_buf, cache_size);
    return;  // 캐시로 응답
  }

  /* server로 포워딩 */
  int server_fd = Open_clientfd(client_hostname, client_port);
  if (server_fd < 0) {
    client_error(client_fd, client_method, "502", "Bad Gateway",
                 "Failure : proxy -> server");
    return;
  }
  Rio_readinitb(&server_rio, server_fd);

  Rio_writen(server_fd, request_buf,
             strlen(request_buf));  // 서버에 요청 헤더 전송

  read_requesthdrs(&client_rio, request_buf, server_fd, client_hostname,
                   client_port);  // 나머지 헤더 전송

  /* 응답을 client로 포워딩 */
  cache_size = 0;
  int is_cacheable = 1;
  ssize_t n;
  while ((n = Rio_readnb(&server_rio, request_buf, MAXLINE)) > 0) {
    Rio_writen(client_fd, request_buf, n);

    if (!is_cacheable) continue;

    // 캐시 버퍼 채우기
    if (cache_size + n < MAX_OBJECT_SIZE)
      memcpy(cache_buf + cache_size, request_buf, n);
    else
      is_cacheable = 0;
    cache_size += n;
  }

  // 캐시 저장
  if (is_cacheable && cache_size < MAX_OBJECT_SIZE)
    write_cache(client_uri, cache_buf, cache_size);

  Close(server_fd);
};

void parse_uri(char* uri, char* hostname, char* port, char* path) {
  char *hostbegin, *hostend, *pathbegin, *portbegin;
  char temp_uri[MAXLINE];
  *port = '\0';

  strcpy(temp_uri, uri);

  // "http://" 건너뛰기
  if (strncasecmp(temp_uri, "http://", 7) == 0)
    hostbegin = temp_uri + 7;
  else
    hostbegin = temp_uri;

  // path
  pathbegin = strchr(hostbegin, '/');
  if (pathbegin)
    strcpy(path, pathbegin);
  else
    strcpy(path, "/");  // 경로 없으면 기본값

  // 호스트와 포트 분리
  if (pathbegin) *pathbegin = '\0';  // '/'를 NULL로 바꿔서 host부분만 남김

  portbegin = strchr(hostbegin, ':');
  if (portbegin) {
    *portbegin = '\0';            // 호스트 자르기
    strcpy(port, portbegin + 1);  // 포트 복사
  } else {
    strcpy(port, "80");  // 기본 포트
  }

  strcpy(hostname, hostbegin);
}

void client_error(int fd, char* cause, char* errnum, char* shortmsg,
                  char* longmsg) {
  char buf[MAXLINE], body[MAXBUF];

  /* Build the HTTP response body */
  sprintf(body, "<html><title>Tiny Error</title>");
  sprintf(body,
          "%s<body bgcolor="
          "ffffff"
          ">\r\n",
          body);
  sprintf(body, "%s%s: %s\r\n", body, errnum, shortmsg);
  sprintf(body, "%s<p>%s: %s\r\n", body, longmsg, cause);
  sprintf(body, "%s<hr><em>The Tiny Web server</em>\r\n", body);

  /* Print the HTTP response */
  sprintf(buf, "HTTP/1.0 %s %s\r\n", errnum, shortmsg);
  Rio_writen(fd, buf, strlen(buf));
  sprintf(buf, "Content-type: text/html\r\n");
  Rio_writen(fd, buf, strlen(buf));
  sprintf(buf, "Content-length: %d\r\n\r\n", (int)strlen(body));
  Rio_writen(fd, buf, strlen(buf));
  Rio_writen(fd, body, strlen(body));
}

void read_requesthdrs(rio_t* rio, char* buf, int fd, char* hostname,
                      char* port) {
  while (1) {
    Rio_readlineb(rio, buf, MAXLINE);
    if (!strcmp(buf, "\r\n")) break;

    if (strncasecmp(buf, "Host", 4) == 0 ||
        strncasecmp(buf, "User-Agent", 10) == 0 ||
        strncasecmp(buf, "Connection", 10) == 0 ||
        strncasecmp(buf, "Proxy-Connection", 16) == 0)
      continue;  // 재정의할 헤더이므로 건너뛰기

    // 나머지 헤더는 그대로 전달
    Rio_writen(fd, buf, strlen(buf));
  }

  // 필수 헤더
  sprintf(buf, "Host: %s\r\n", hostname);
  Rio_writen(fd, buf, strlen(buf));
  sprintf(buf, "%s", user_agent_hdr);
  Rio_writen(fd, buf, strlen(buf));
  sprintf(buf, "Connection: close\r\n");
  Rio_writen(fd, buf, strlen(buf));
  sprintf(buf, "Proxy-Connection: close\r\n");
  Rio_writen(fd, buf, strlen(buf));
  sprintf(buf, "\r\n");  // 헤더 끝
  Rio_writen(fd, buf, strlen(buf));
}

// 캐시 구조
typedef struct {
  char uri[MAXLINE];
  char obj[MAX_OBJECT_SIZE];
  int size;
  time_t last_used;
  int valid;  // 빈 슬롯 여부 (1: 사용중)
} cache_block;

typedef struct {
  cache_block blocks[CACHE_BLOCK_COUNT];  // TODO: 동적할당
  pthread_mutex_t lock;
} cache_t;

cache_t cache;

void cache_init() {
  pthread_mutex_init(&cache.lock, NULL);
  for (int i = 0; i < CACHE_BLOCK_COUNT; i++) {
    cache.blocks[i].valid = 0;
    cache.blocks[i].size = 0;
    cache.blocks[i].last_used = 0;
  }
}

// LRU
int evict_lru() {
  int target = -1;
  time_t oldest = time(NULL);

  for (int i = 0; i < CACHE_BLOCK_COUNT; i++) {
    if (!cache.blocks[i].valid) {
      target = i;
      break;
    }

    // 공간 없으면 공간확보
    if (cache.blocks[i].last_used < oldest) {
      oldest = cache.blocks[i].last_used;
      target = i;
    }
  }

  return target;
}

int read_cache(char* uri, char* buf) {
  // lock
  pthread_mutex_lock(&cache.lock);

  // 캐시 검색
  for (int i = 0; i < CACHE_BLOCK_COUNT; i++) {
    // 찾았을 경우
    if (cache.blocks[i].valid && strcmp(uri, cache.blocks[i].uri) == 0) {
      memcpy(buf, cache.blocks[i].obj, cache.blocks[i].size);
      cache.blocks[i].last_used = time(NULL);
      pthread_mutex_unlock(&cache.lock);  // unlock
      printf("[HIT] %s (%d bytes)\n", uri,
             cache.blocks[i].size);  // 캐시 히트 처리
      return cache.blocks[i].size;
    }
  }

  // 못 찾았을 경우
  pthread_mutex_unlock(&cache.lock);  // unlock
  printf("[MISS] %s\n", uri);         // 캐시 미스 처리
  return 0;
};

// 캐시 저장
void write_cache(char* uri, char* obj, int size) {
  if (size > MAX_OBJECT_SIZE) return;  // 콘텐츠 용량 크면 캐싱 안 함

  // lock
  pthread_mutex_lock(&cache.lock);

  int target = evict_lru();

  // 캐시 저장
  cache.blocks[target].valid = 1;
  strcpy(cache.blocks[target].uri, uri);
  memcpy(cache.blocks[target].obj, obj, size);
  cache.blocks[target].size = size;
  cache.blocks[target].last_used = time(NULL);

  pthread_mutex_unlock(&cache.lock);  // unlock
  printf("[STORE] %s (%d bytes)\n", uri, size);
};
