#include <stdio.h>

#include "csapp.h"

void evict_lru();
void read_cache(char uri, char buf);
void write_cache(char uri, char obj, int size);
void* thread(void* vargp);
void doit(int fd);

/* Recommended max cache and object sizes */
#define MAX_CACHE_SIZE 1049000  // 넘어가면 캐시 정리
#define MAX_OBJECT_SIZE 102400  // 넘어가는 콘텐츠는 캐시 대상 x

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
int main() {
  printf("%s", user_agent_hdr);
  // 연결 요청 받기
  // 쓰레드 생성해서 작업 할당
  return 0;
}

void* thread(void* vargp) {
  // 스레드를 detach 상태로 변경
  // doit 호출
  // 소켓 연결 정리
}

void doit(int fd) {
  // 요청 확인
  // 요청 헤더 파싱
  // 서버와 연결
  // 서버로 요청 포워딩
  // 응답을 클라이언트로 보내기
};

// 캐시 구조
typedef struct {
  char uri[MAXLINE];
  char obj[MAX_OBJECT_SIZE];
  int size;
  __time_t last_used;
} cache_block;

cache_block cache[MAX_CACHE_SIZE];

// LRU
void evict_lru() {}

// lock 보호
// pthread_rwlock_t cache_lock;
// pthread_rwlock_init(&cache_lock, NULL);

void read_cache(char uri, char buf) {
  // lock
  // 캐시 검색

  // 캐시 히트 처리
  // unlock
};

// 캐시 저장
void write_cache(char uri, char obj, int size) {
  // lock
  // 공간 없으면 공간확보
  // 캐시 저장
  // unlock
};