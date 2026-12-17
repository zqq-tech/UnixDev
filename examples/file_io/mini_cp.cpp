#include<iostream>
#include<cstdio>
#include<fcntl.h>
#include<unistd.h>
#include "io_utils.hpp"
using namespace std;

int main(int argc,char* argv[])
{
    if(argc!=3)
    {
        cerr<<"Usage:mini_cp <source> <destination>\n";
        return 1;
    }
    int src_fd=open(argv[1],O_RDONLY);
    if(src_fd==-1){
        perror("open source");
        return 1;
    }

    int dst_fd=open(
        argv[2],
        O_WRONLY | O_CREAT | O_EXCL,
        0644
    );

    if(dst_fd==-1){
        perror("open destination");
        close(src_fd);
        return 1;
    }

    char buffer[4096];
    size_t total=0;
    bool success=true;

    while(true)
    {
        ssize_t n=read_retry(
            src_fd,
            buffer,
            sizeof(buffer)
        );

        if(n==-1){
            perror("read");
            success=false;
            break;
        }
        if(n==0)
            break;

        if(!write_all(
            dst_fd,
            buffer,
            static_cast<size_t>(n)
        )){
            perror("write");
            success=false;
            break;
        }
        total+=static_cast<size_t>(n);
    }
    close(src_fd);
    if(close(dst_fd)==-1){
        perror("close destination");
        success=false;
    }
    if(!success){
        cerr<<"Copy failed;destination may be incomplete.\n";
        return 1;
    }
    cout<<"Copy completed successfully.\n";
    cout<<"Bytes copied:"<<total<<endl;

    return 0;
}