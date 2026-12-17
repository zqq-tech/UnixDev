#pragma once
#include<unistd.h>
#include<cerrno>
#include<cstddef>

//读取数据，处理信号中断
inline ssize_t read_retry(int fd,void* buffer,size_t size){
    ssize_t n;
    do{
        n=read(fd,buffer,size);
    }while(n==-1&&errno==EINTR);
    return n;
}

//循环写入，确保所有数据写完
inline bool write_all(int fd,char* buffer,size_t size){
    size_t written=0;
    while(written<size){
        ssize_t n=write(
            fd,
            buffer+written,
            size-written
        );
        if(n==-1){
            if(errno==EINTR)
                continue;
            return false;
        }
        if(n==0){
            errno=EIO;
            return false;
        }
        written+=static_cast<size_t>(n);
    }
    return true;
}