#include<iostream>
#include<cstdio>
#include<fcntl.h>
#include<unistd.h>
#include <sys/stat.h>

#include"io_utils.hpp"
using namespace std;

int main(int argc,char* argv[])
{
    if(argc!=2)
    {
        cerr << "Usage: sparse_file <output_file>\n";
        return 1;
    }

    int fd=open(
        argv[1],
        O_WRONLY | O_CREAT | O_TRUNC,
        0644
    );

    if(fd==-1)
    {
        perror("open");
        return 1;
    }

    constexpr off_t file_size=10*1024*1024;

    //定位到10MiB文件的最后一个字节
    if(lseek(fd,file_size-1,SEEK_CUR)==-1){
        perror("lseek");
        close(fd);
        return 1;
    }

    //只写入1个字节
    if(!write_all(fd,"X",1))
    {
        perror("write");
        close(fd);
        return 1;
    }

    struct stat info{};

    if(fstat(fd,&info)==-1)
    {
        perror("fstat");
        close(fd);
        return 1;
    }

    cout<<"Logical size: "
              << info.st_size << " bytes\n";

    cout << "Allocated space: "
              << info.st_blocks * 512 << " bytes\n";

    if(close(fd)==-1)
    {
        perror("close");
        return 1;
    }
    return 0;
}