#include<iostream>
#include<string>
#include<cstdio>
#include<ctime>
#include<sys/stat.h>
#include<fcntl.h>
#include<unistd.h>
using namespace std;

string get_file_type(mode_t mode)
{
    if(S_ISREG(mode)){
        return "Regulare file";
    }
    if(S_ISDIR(mode)){
        return "Directoy";
    }
    if(S_ISLNK(mode)){
        return "Symbolic link";
    }
    if(S_ISCHR(mode)){
        return "Character device";
    }
    if(S_ISBLK(mode)){
        return "Block device";
    }
    if(S_ISFIFO(mode)){
        return "Named pipe";
    }
    if(S_ISSOCK(mode)){
        return "Socket";
    }
    return "Unknow";
}

void print_file_info(const struct stat& info)
{
    cout<<"File type:"
        <<get_file_type(info.st_mode)<<endl;
    cout<<"Inode:"<<info.st_ino<<endl;
    cout<<"Hard links:"<<info.st_nlink<<endl;
    cout<<"File size:"<<info.st_size<<" bytes"<<endl;
    cout<<"Allocated space:"<<info.st_blocks<<endl;
    cout<<"UID:"<<info.st_uid<<endl;
    cout<<"GID:"<<info.st_gid<<endl;
    cout<<"Permissions:"
        <<oct<<(info.st_mode & 07777)
        <<dec<<endl;
    cout<<"Last modified:"<<ctime(&info.st_mtime);
}
int main(int argc,char* argv[])
{
    if(argc!=2)
    {
        cerr << "Usage: file_info <file>\n";
        return 1;
    }

    struct stat info{};

    if(lstat(argv[1],&info)==-1)
    {
        perror("lstat");
        return 1;
    }
    cout<<"=== lstat result===\n";

    print_file_info(info);

    //如果是符号链接，进一步查看目标文件
    if(S_ISLNK(info.st_mode))
    {
        cout<<"\n=== stat result ===\n";

        if(stat(argv[1],&info)==-1)
        {
            perror("stat");
            return 1;
        }
        print_file_info(info);
    }

    //对普通文件验证 fstat
    if(S_ISREG(info.st_mode)){
        int fd=open(argv[1],O_RDONLY | O_NONBLOCK);

        if(fd==-1)
        {
            perror("open");
            return 1;
        }

        if(fstat(fd,&info)==-1)
        {
            perror("fstat");
            close(fd);
            return 1;
        }
        cout<<"\n=== fstat result ===\n";
        print_file_info(info);

        close(fd);
    }

}