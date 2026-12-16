#include<iostream>
#include<unistd.h>
using namespace std;
int main(){
    cout<<"Hello,UNIX!"<<endl;
    cout<<"Process ID:"<<getpid()<<endl;
    cout<<"Parent Process ID:"<<getppid()<<endl;
    return 0;
}