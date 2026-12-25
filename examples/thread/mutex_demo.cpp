#include <iostream>
#include <cstring>
#include <cstdlib>
#include <pthread.h>

using namespace std;

constexpr int THREAD_COUNT=4;
constexpr int LOOP_COUNT=100000;

long long counter=0;

pthread_mutex_t counter_mutex=PTHREAD_MUTEX_INITIALIZER;

//统一处理pthread错误
void check(int rc,const char* operation)
{
    if(rc!=0){
        cerr<<operation<<": "
            <<strerror(rc)<<endl;

        abort();
    }
}

void* increase_counter(void* arg){
    (void)arg;
    for(int i=0;i<LOOP_COUNT;++i){
        check(
            pthread_mutex_lock(&counter_mutex),
            "pthread_mutex_lock"
        );
        //临界区
        ++counter;
        check(
            pthread_mutex_unlock(&counter_mutex),
            "pthread_mutex_unlock"
        );
    }
    return nullptr;
}
int main(){
    pthread_t threads[THREAD_COUNT];
    for(int i=0;i<THREAD_COUNT;++i){
        check(
            pthread_create(
            &threads[i],
            nullptr,
            increase_counter,
            nullptr
        ),
        "pthread_create"
    );
    }
    for(int i=0;i<THREAD_COUNT;++i){
        check(
            pthread_join(threads[i],nullptr),
            "pthread_join"
        );
    }
    cout<<"Expected:"
        <<THREAD_COUNT*LOOP_COUNT<<endl;

    cout<<"Actual:"
        <<counter<<endl;

    check(pthread_mutex_destroy(&counter_mutex),
    "pthread_mutex_destroy");

    return counter == THREAD_COUNT * LOOP_COUNT
    ? 0 : 1;
}