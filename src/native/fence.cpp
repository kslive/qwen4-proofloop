// Launch only sandbox-exec in the isolated work directory with bounded resources.
#include <sys/resource.h>
#include <sys/stat.h>
#include <cstdlib>
#include <cstring>
#include <unistd.h>
namespace {
bool limit(int key,rlim_t target){
    rlimit val{};
    if(getrlimit(key,&val))return false;
    if(val.rlim_max>target)val.rlim_max=target;
    if(val.rlim_cur>val.rlim_max)val.rlim_cur=val.rlim_max;
    return setrlimit(key,&val)==0;
}
}
int main(int argc,char** argv){
    if(argc<5||std::strcmp(argv[2],"/usr/bin/sandbox-exec")||!std::getenv("HOME")||
        std::strcmp(argv[1],std::getenv("HOME")))return 44;
    umask(0077);
    if(chdir(argv[1])||!limit(RLIMIT_CPU,65)||!limit(RLIMIT_NOFILE,512)||
       !limit(RLIMIT_FSIZE,96*1024*1024)||!limit(RLIMIT_CORE,0))return 45;
    execv("/usr/bin/sandbox-exec",argv+2);
    return 46;
}
