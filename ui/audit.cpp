#include "geometry.hpp"
#include <csignal>
using namespace proof;
int main(int argc,char** argv){
    std::signal(SIGPIPE,SIG_IGN);
    try{
        require(argc==2,"provide-frame-stem");
        Environment env;
        env.root=fs::current_path();env.bin=fs::canonical(argv[0]).parent_path();
        auto report=inspect_frame(env,argv[1]);
        emit(report);return flag(report,"pass")?0:3;
    }catch(const std::exception&){std::cerr<<"incomplete-frame-evidence\n";return 2;}
}
