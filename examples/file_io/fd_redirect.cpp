#include<iostream>
#include<cstdio>
#include<fcntl.h>
#include<unistd.h>
#include"io_utils.hpp"

using namespace std;

int main(int argc,char* argv[]){
    if(argc!=2){
        cerr<<"Usage:fd_redirect <output_file>\n";
        return 1;
    }
    //保存原来的标准输出
    int saved_stdout=dup(STDOUT_FILENO);
    if(saved_stdout==-1)
    {
        perror("dup");
        return 1;
    }

    //打开输出文件
    int fd=open(
        argv[1],
        O_WRONLY | O_CREAT | O_TRUNC,
        0644
    );

    if(fd==-1)
    {
        perror("open");
        close(saved_stdout);
        return 1;
    }
    
    //讲标准输出重定向到文件
    if(dup2(fd,STDOUT_FILENO)==-1)
    {
        perror("dup2");
        close(fd);
        close(saved_stdout);
        return 1;
    }

    //此时fd=1已经指向文件
    close(fd);
    const char message[]="Hello from redirected stdout!\n";
    bool success=write_all(
        STDOUT_FILENO,
        message,
        sizeof(message)-1
    );
    if(!success)
       perror("write");

    //恢复原来的标准输出
    if(dup2(saved_stdout,STDOUT_FILENO)==-1)
    {
        perror("dup2");
        close(saved_stdout);
        return 1;
    }
    close(saved_stdout);
    cout<<"Standerd output restored.\n";
    return success?0:1;    

}