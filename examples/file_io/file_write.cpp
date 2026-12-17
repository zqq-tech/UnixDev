#include<iostream>
#include<string>
#include<cstdio>
#include<fcntl.h>
#include<unistd.h>

#include"io_utils.hpp"

using namespace std;

int main(int argc,char* argv[]){
    if(argc!=3 && argc!=4){
        cerr
            <<"Usage:file_write<file><text>[--append]\n";
        return 1;
    }
    bool append=false;
    if(argc==4){
        if(string(argv[3])!="--append"){
            cerr<<"Invalid option\n";
            return 1;
        }
        append = true;
    }
    int flags=O_WRONLY| O_CREAT;
    flags |=append?O_APPEND:O_TRUNC;
    int fd=open(argv[1],flags,0644);
    if(fd==1){
        perror("open");
        return 1;
    }
    string text=string(argv[2])+'\n';
    if(!write_all(fd,text.data(),text.size())){
        perror("write");
        close(fd);
        return 1;
    }
    if(close(fd)==-1){
        perror("close");
        return 1;
    }
    cout<<"File descriptor:"<<fd<<endl;
    cout<<"Bytes written:"<<text.size()<<endl;
    return 0;
}