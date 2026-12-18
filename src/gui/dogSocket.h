#pragma once
#include <sys/file.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>
#include <string>
#include <sstream>

class DogSocket {
  int listener=-1, client=-1, lockFd=-1;
  Uint32 accepted=0;
  std::string bound;

 public:
  DogSocket() {
    const char* dir=getenv("FURNACE_CONTROL_DIR");
    if (!dir || dir[0]!='/') return;
    struct stat st{};
    if (lstat(dir,&st) || !S_ISDIR(st.st_mode) || st.st_uid!=geteuid()) return;
    const char* group=getenv("DJ_CONTROL_GID");
    if (group) {
      if (std::to_string(st.st_gid)!=group || (st.st_mode&02777)!=02770) return;
    } else if (st.st_mode&077) return;
    std::string path=std::string(dir)+"/furnace.sock";
    sockaddr_un addr{};
    if (path.size()>=sizeof(addr.sun_path)) return;
    addr.sun_family=AF_UNIX;
    strcpy(addr.sun_path,path.c_str());
    lockFd=open((path+".lock").c_str(),O_CREAT|O_RDONLY|O_NOFOLLOW|O_CLOEXEC,0600);
    if (lockFd<0 || flock(lockFd,LOCK_EX|LOCK_NB)) return;
    if (!lstat(path.c_str(),&st)) {
      if (!S_ISSOCK(st.st_mode) || st.st_uid!=geteuid() || unlink(path.c_str())) return;
    }
    listener=socket(AF_UNIX,SOCK_SEQPACKET|SOCK_NONBLOCK|SOCK_CLOEXEC,0);
    if (listener<0 || bind(listener,(sockaddr*)&addr,sizeof(addr))) return;
    bound=path;
    if (chmod(path.c_str(),group ? 0660 : 0600) || listen(listener,8)) {
      close(listener);
      listener=-1;
    }
  }

  ~DogSocket() {
    if (client>=0) close(client);
    if (listener>=0) close(listener);
    if (!bound.empty()) unlink(bound.c_str());
    if (lockFd>=0) close(lockFd);
  }

  template<typename Handler>
  bool pollRequest(Handler handle) {
    if (listener<0) return false;
    if (client<0) {
      client=accept4(listener,nullptr,nullptr,SOCK_NONBLOCK|SOCK_CLOEXEC);
      if (client<0) return false;
      accepted=SDL_GetTicks();
    }
    char buf[160]; // melodybank: up to 128 channel selection bits
    pollfd peer{client,POLLIN,0};
    if (poll(&peer,1,0)>0 && (peer.revents&(POLLHUP|POLLERR))) {
      close(client);
      client=-1;
      return true;
    }
    int n=recv(client,buf,sizeof(buf),MSG_TRUNC);
    if (n<0 && errno==EAGAIN && SDL_GetTicks()-accepted<750) return true;
    if (n>0) {
      std::string reply=n>(int)sizeof(buf) ? "error size" : handle(std::string(buf,n));
      send(client,reply.data(),reply.size(),MSG_NOSIGNAL);
    }
    close(client);
    client=-1;
    return true;
  }
};
