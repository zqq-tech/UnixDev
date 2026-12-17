#include<iostream>
#include<cstdio>
#include<fcntl.h>
#include<unistd.h>

#include"io_utils.hpp"

using namespace std;

int main()
{
    int pipe_fd[2];

    //创建管道
    if(pipe(pipe_fd)==-1)
    {
        perror("pipe");
        return 1;
    }

    int read_fd=pipe_fd[0];
    int write_fd=pipe_fd[1];
    
    //获取读端原有状态
    int flags=fcntl(read_fd,F_GETFL);

    if(flags==-1)
    {
        perror("fcntl");
        close(read_fd);
        close(write_fd);
        return 1;
    }

    //设置为非阻塞模式
    if(fcntl(read_fd,F_SETFL,flags | O_NONBLOCK)==-1)
    {
        perror("fcntl");
        close(read_fd);
        close(write_fd);
        return 1;
    }

    char buffer[128];

    //此时管道为空，但写端还没有关闭
    ssize_t n=read_retry(read_fd,buffer,sizeof(buffer));

    if(n==-1&&
        (errno==EAGAIN||errno==EWOULDBLOCK))
    {
        cout<<"No data available. Read returned immediately.\n";
    }
    else
    {
        cerr<<"Unexpected read result.\n";
        close(read_fd);
        close(write_fd);
        return 1;
    }

    //向管道写入数据
    const char message[]="Hello Pipe";
    if(!write_all(write_fd,message,sizeof(message) ))
    {
        perror("write");
        close(read_fd);
        close(write_fd);
        return 1;
    }

    //写入数据后再次读取
    n=read_retry(read_fd,buffer,sizeof(buffer));
    if(n>0)
    {
        cout<<"Received:";
        cout.write(buffer,n);
        cout<<endl;
    }
    else
    {
        if(n==-1)
            perror("read");
        
        close(read_fd);
        close(write_fd);
        return 1;
    }

    //关闭管道写端
    close(write_fd);
    n=read_retry(read_fd,buffer,sizeof(buffer));
    if(n==0)
    {
        cout<<"EOF"<<endl;

    }
    close(read_fd);
    return n==0?0:1;

}