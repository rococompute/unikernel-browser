#define _GNU_SOURCE
#include <sys/epoll.h>
#include <sys/eventfd.h>
#include <stdio.h>
#include <stdint.h>
#include <unistd.h>
#define CHECK(c) do { if(!(c)) { fprintf(stderr,"failure at %d\n",__LINE__);return 1; } } while(0)
int main(void) {
    int ep=epoll_create1(0);
    CHECK(ep>=0);
    for (int i=0;i<100;i++) {
        int fd=eventfd(0,EFD_NONBLOCK),dupfd=dup(fd);
        uint64_t val=1;
        struct epoll_event want={.events=EPOLLIN,.data.u64=(uint64_t)(1000+i)},got;
        CHECK(fd>=0 && dupfd>=0 && epoll_ctl(ep,EPOLL_CTL_ADD,fd,&want)==0);
        CHECK(epoll_wait(ep,&got,1,0)==0);
        CHECK(close(fd)==0 && write(dupfd,&val,8)==8);
        CHECK(epoll_wait(ep,&got,1,0)==1 && got.data.u64==want.data.u64);
        CHECK(close(dupfd)==0);
        CHECK(epoll_wait(ep,&got,1,0)==0);
        int replacement=eventfd(1,EFD_NONBLOCK);
        CHECK(replacement==fd && epoll_wait(ep,&got,1,0)==0);
        CHECK(epoll_ctl(ep,EPOLL_CTL_ADD,replacement,&want)==0);
        CHECK(epoll_wait(ep,&got,1,0)==1 && got.data.u64==want.data.u64);
        CHECK(close(replacement)==0 && epoll_wait(ep,&got,1,0)==0);
    }
    CHECK(close(ep)==0);puts("WATCHES 100");return 0;
}
