#include<iostream>
#include<cstdio>
#include<fcntl.h>
#include<unistd.h>

#include"io_utils.hpp"

using namespace std;

int main(int argc,char* argv[]){
    if(argc!=2){
        cerr<<"Usage:file_read <file>\n";
        return 1;
    }

    int fd=open(argv[1],O_RDONLY);
    if(fd==-1){
        perror("open");
        return 1;
    }
    char buffer[8];
    size_t total=0;
    while(true){
        ssize_t n=read_retry(fd,buffer,sizeof(buffer));
        if(n==-1){
            perror("read"); //输出错误
            close(fd);  //关闭文件
            return 1;   //结束程序
        }
        if(n==0)
            break;
        if(!write_all(
            STDOUT_FILENO,
            buffer,
            static_cast<size_t>(n)
        )){
        perror("write");
        close(fd);
        return 1;
    }
    total +=static_cast<size_t>(n);
}
close(fd);
cerr<<"Total bytes read:"<<total<<endl;
return 0;

}