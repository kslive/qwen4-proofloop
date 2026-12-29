#pragma once
// A test-only HTTP server. The only possible listeners are local ephemeral
// endpoints, and each instance has its own request counter and handler.
#include "script.hpp"
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <thread>
#include <unistd.h>
#include <utility>
namespace proof::test {
struct Reply {
    string content;
    int status=200;
    size_t fragment=4096;
};
struct Socket {
    int fd=-1;
    Socket()=default;
    explicit Socket(int value):fd(value){}
    Socket(const Socket&)=delete;
    Socket& operator=(const Socket&)=delete;
    ~Socket(){if(fd>=0)::close(fd);}
};
struct Server {
    using Handler=std::function<Reply(const string&,const Json&)>;
    Handler respond;
    Socket listener;
    fs::path directory;
    string route;
    std::atomic_int requests=0;
    std::exception_ptr failure;
    std::jthread worker;
    Server(Handler handler,bool local_socket=false):respond(std::move(handler)){
        const auto family=local_socket?AF_UNIX:AF_INET;
        auto& fd=listener.fd;
        fd=::socket(family,SOCK_STREAM,0);
        require(fd>=0&&fcntl(fd,F_SETFD,FD_CLOEXEC)==0,"test-listener");
        if(local_socket){
            directory=fs::path("/tmp")/("q4-"+random_id());
            private_dir(directory);
            route=(directory/"model.sock").string();
            sockaddr_un address{};
            address.sun_family=AF_UNIX;
            require(route.size()<sizeof address.sun_path,"test-route-length");
            std::copy(route.begin(),route.end(),address.sun_path);
            require(::bind(fd,reinterpret_cast<sockaddr*>(&address),sizeof address)==0,"test-unix-bind");
        }else{
            sockaddr_in address{};
            address.sin_family=AF_INET;
            address.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
            socklen_t size=sizeof address;
            auto p=reinterpret_cast<sockaddr*>(&address);
            require(::bind(fd,p,size)==0&&getsockname(fd,p,&size)==0,"test-loopback-bind");
            route=std::to_string(ntohs(address.sin_port));
        }
        require(::listen(fd,8)==0,"test-listen");
        worker=std::jthread([this](std::stop_token stop){
            try{
                while(!stop.stop_requested()){
                    pollfd event{listener.fd,POLLIN,0};
                    auto n=::poll(&event,1,25);
                    if(n<0&&errno==EINTR)continue;
                    require(n>=0,"test-poll");
                    if(!n||!(event.revents&POLLIN))continue;
                    Socket peer(::accept(listener.fd,nullptr,nullptr));
                    require(peer.fd>=0&&fcntl(peer.fd,F_SETFD,FD_CLOEXEC)==0,"test-accept");
                    timeval timeout{5,0};
                    for(int o:{SO_SNDTIMEO,SO_RCVTIMEO})
                        require(setsockopt(peer.fd,SOL_SOCKET,o,&timeout,sizeof timeout)==0,"test-timeout");
#ifdef SO_NOSIGPIPE
                    int on=1;
                    require(setsockopt(peer.fd,SOL_SOCKET,SO_NOSIGPIPE,&on,sizeof on)==0,"test-nosigpipe");
#endif
                    serve(peer.fd);
                }
            }catch(...){failure=std::current_exception();}
        });
    }
    void serve(int fd){
        string bytes;
        auto read=[&](){
            char block[8192];
            auto n=::recv(fd,block,sizeof block,0);
            require(n>0&&bytes.size()<8*MiB,"test-bad-request");
            bytes.append(block,size_t(n));
        };
        while(bytes.find("\r\n\r\n")==string::npos)read();
        auto start=bytes.find(' ')+1;
        auto path=bytes.substr(start,bytes.find(' ',start)-start);
        auto boundary=bytes.find("\r\n\r\n")+4;
        auto key=bytes.find("\r\nContent-Length:");
        size_t length=key<boundary?std::stoull(bytes.substr(key+17)):0;
        while(bytes.size()-boundary<length)read();
        auto data=length?parse(string_view(bytes).substr(boundary,length)):obj();
        requests++;
        auto res=respond(path,data);
        string payload="HTTP/1.1 "+std::to_string(res.status)+" Response\r\nConnection: close\r\nContent-Length: "+
            std::to_string(res.content.size())+"\r\nContent-Type: "+
            string(path.ends_with("completions")?"text/event-stream":"application/json")+"\r\n\r\n"+res.content;
        for(size_t i=0;i<payload.size();){
            int flags=0;
#ifdef MSG_NOSIGNAL
            flags=MSG_NOSIGNAL;
#endif
            const auto sent=::send(fd,payload.data()+i,std::min(res.fragment,payload.size()-i),flags);
            if(sent<0&&(errno==EPIPE||errno==ECONNRESET))return;
            require(sent>0,"test-send");
            i+=size_t(sent);
        }
    }
    void finish(){
        if(worker.joinable()){worker.request_stop();worker.join();}
        if(failure)std::rethrow_exception(failure);
    }
    ~Server(){
        if(worker.joinable()){worker.request_stop();worker.join();}
        if(!directory.empty()){
            std::error_code ec;
            fs::remove(directory/"model.sock",ec);
            fs::remove(directory,ec);
        }
    }
};
inline string event(const Json& value){return "data: "+value.dump()+"\r\n\r\n";}
inline string part(Json delta,Json reason=nullptr,string selected=string(model)){
    return event({{"model",selected},{"choices",Json::array({Json{{"delta",std::move(delta)},{"finish_reason",reason}}})}});
}
inline string measured(int count=13){
    return event({{"choices",arr()},{"usage",{{"completion_tokens",count},{"prompt_tokens",22},
        {"prompt_tokens_details",{{"cached_tokens",13}}}}}});
}
inline const string eos="data: [DONE]\n";
inline const string identity=Json{{"data",Json::array({Json{{"id",model}}})}}.dump();
inline string answer(const Json& response){
    return part({{"content",response.dump()}},"stop")+measured()+eos;
}
} // namespace proof::test
