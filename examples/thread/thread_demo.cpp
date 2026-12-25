#include<iostream>
#include<cstring>
#include<pthread.h>
#include<unistd.h>
#include<sys/syscall.h>

using namespace std;

struct Task
{
    int start;
    int end;
    long long result;
};

//线程工作函数
void* calculate_sum(void* arg){
    Task* task=static_cast<Task*>(arg);
    task->result=0;
    for(int i=task->start;i<=task->end;++i){
        task->result+=i;
    }
    return nullptr;
}

int main(){
    pthread_t threads[2];
    Task task[2]={
        {1,50,0},
        {51,100,0}
    };

    int created=0;

    //创建两个线程
    for(int i=0;i<2;++i){
        int rc=pthread_create(
            &threads[i],
            nullptr,
            calculate_sum,
            &task[i]
        );

        if(rc!=0){
            cerr<<"pthread_create:"
                <<strerror(rc)<<endl;

            break;
        }
        ++created;
    }

    //等待已经成功创建的线程
    for(int i=0;i<created;i++){
        int rc=pthread_join(
            threads[i],
            nullptr
        );
        if(rc!=0)
        {
            cerr<<"pthread_join:"
                <<strerror(rc)<<endl;

            return 1;
        }
    }
    if(created!=2)
        return 1;

    cout<<"Thread 1 result:"
        <<task[0].result<<endl;
    
    cout<<"Thread 2 result:"
        <<task[1].result<<endl;
    
    cout<<"Total sum:"
        <<task[0].result+task[1].result
        <<endl;
    
    return 0;

}