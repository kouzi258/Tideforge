// Preserve the last fully recorded turn of an interrupted desktop match.
// Accepts only a missing footer. Never skip a malformed row or failed receipt.
#include "arena/arena.cpp"
using namespace forge;
using namespace forge::arena;
int wmain(int argc, wchar_t** argv) try {
    if(argc!=3)throw std::runtime_error("recover_player SOURCE.tfr NEW_COPY.tfr");
    fs::path source(argv[1]),output(argv[2]);
    if(source.extension()!=L".tfr"||output.extension()!=L".tfr")
        throw std::runtime_error("expected TFR files");
    struct ReaderLock {
        HANDLE h;
        ~ReaderLock(){if(h!=INVALID_HANDLE_VALUE)CloseHandle(h);}
    } lock{CreateFileW(source.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr)};
    if(lock.h==INVALID_HANDLE_VALUE)throw std::runtime_error("missing or active recording");
    Playback film(source);
    ReplayReader reader(film);
    if(!reader.match.cfg.human||reader.p.rich)throw std::runtime_error("expected a desktop match");
    bool incomplete=false;
    try {while(film.tick()){}}
    catch(const Issue& e){if(e.code!="incomplete")throw;incomplete=true;}
    if(!incomplete||reader.g.frame<=0||reader.p.left!=0||reader.match.done())
        throw std::runtime_error("not an unfinished complete turn");
    // Only close a clean, newline-terminated journal after every tick has passed playback.
    std::ifstream in(source,std::ios::binary);
    in.seekg(-1,std::ios::end);
    if(in.get()!='\n')throw std::runtime_error("truncated last row");
    auto state=finalData(reader.match);
    if(state.at("result")!="interrupted")throw std::runtime_error("unexpected result");
    auto end=J{{"end",state},{"trace",reader.p.trace.hex()}}.dump()+"\n";
    if(!CopyFileW(source.c_str(),output.c_str(),TRUE))throw std::runtime_error("choose a new output file");
    std::ofstream out(output,std::ios::binary|std::ios::app);
    out<<end;out.close();
    if(!out)throw std::runtime_error("failed to finish output");
    Playback check(output);while(check.tick()){}
    if(!check.finished()||!check.interrupted()||replaySignature(check.game())!=replaySignature(reader.g))
        throw std::runtime_error("copy verification failed");
    std::cout<<state.dump()<<'\n';
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
