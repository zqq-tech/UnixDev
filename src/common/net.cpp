#include "unixshare/net.hpp"
#include<sys/socket.h>
#include<cerrno>

using namespace std;

namespace unixshare{
    bool send_all(int fd,string_view data){
        size_t total=0;

        while(total<data.size()){
            ssize_t n=send(
                fd,
                data.data()+total,
                data.size()-total,
                MSG_NOSIGNAL
            );

            if(n<0&&errno==EINTR){
                continue;
            }
            if(n<=0){
                return false;
            }
           total += static_cast<size_t>(n);
        }
        return true;
    }
    bool recv_line(int fd,string& line){
        line.clear();
        constexpr size_t MAX_LINE_LENGTH=1024;

        while(true){
            char ch;
            ssize_t n=recv(fd,&ch,1,0);

            if(n<0&&errno==EINTR){
                continue;
            }
            if(n<=0){
                return false;
            }
            if(ch=='\n'){
                return true;
            }
            if(line.size()>=MAX_LINE_LENGTH){
                return false;
            }
            line.push_back(ch);
        }
    }
}