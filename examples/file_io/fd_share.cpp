#include<iostream>
#include<cstdio>
#include<fcntl.h>
#include<unistd.h>
#include"io_utils.hpp"

using namespace std;
bool read_one(int fd,const char* name)
{
    char ch;
    ssize_t n=read_retry(fd,&ch,1);

    if(n==-1)
    {
        perror("read");
        return false;
    }
    if(n==0)
    {
        cerr<<name<<"reached EOF.\n";
        return false;
    }
    cout<<name<<"reads:"<<ch<<endl;
    return true;

}

int main(int argc,char* argv[])
{
    if(argc!=2)
    {
        cerr << "Usage: fd_share <file>\n";
        return 1;
    }

    int fd1=open(argv[1],O_RDONLY);
    if(fd1==-1)
    {
        perror("open");
        return 1;
    }
    //复制fd1
    int fd2=dup(fd1);
    if(fd2==-1)
    {
        perror("dup");
        close(fd1);
        return 1;
    }

    //独立打开同一个文件
    int fd3=open(argv[1],O_RDONLY);
    if(fd3==-1)
    {
        perror("open");
        close(fd1);
        close(fd2);
        return 1;
    }

    bool success=
        read_one(fd1,"fd1")&&
        read_one(fd2,"fd2")&&
        read_one(fd3,"fd3");

    cout<<"fd1 offset:"<<lseek(fd1,0,SEEK_CUR)<<endl;
    cout<<"fd2 offset:"<<lseek(fd2,0,SEEK_CUR)<<endl;
    cout<<"fd3 offset:"<<lseek(fd3,0,SEEK_CUR)<<endl;

    close(fd1);
    close(fd2);
    close(fd3);

    return success ?0 :1;

}