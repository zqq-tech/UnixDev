#include<iostream>
#include<cstdio>
#include<fcntl.h>
#include<unistd.h>
#include "io_utils.hpp"

using namespace std;

bool output_file(int fd)
{
    char buffer[4096];
    while(true)
    {
        ssize_t n=read_retry(fd,buffer,sizeof(buffer));
        if(n==-1){
            perror("read");
            return false;
        }
        if(n==0){
            return true;
        }
        if(!write_all(
            STDOUT_FILENO,
            buffer,
            static_cast<size_t>(n)
        )){
            perror("write");
            return false;
        }
    }
}

int main(int argc,char* argv[]){
    if(argc==1)
        return output_file(STDIN_FILENO)?0:1;

    int result=0;

    for(int i=1;i<argc;++i)
    {
        int fd=open(argv[i],O_RDONLY);
        if(fd==-1){
            perror(argv[i]);
            result=1;
            continue;
        }

        if(!output_file(fd))
            result=1;

        close(fd);
    }
        return result;
    
}
