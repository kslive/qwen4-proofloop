// Driver for one isolated calculation. Values are raw framed strings.
// User code is a separate translation unit with no access to the project.
#include <charconv>
#include <iostream>
#include <string>
#include <vector>
using std::string;
using std::vector;
vector<string> calculate(const vector<string>& values);

static bool size_field(size_t& result){
    string line;
    if(!std::getline(std::cin,line)||line.size()>20||line.empty())return false;
    auto [end,ec]=std::from_chars(line.data(),line.data()+line.size(),result);
    return ec==std::errc{}&&end==line.data()+line.size();
}
int main(){
    size_t count=0;
    if(!size_field(count)||count>4096)return 2;
    vector<string> values(count);
    size_t left=64*1024*1024;
    for(auto& text:values){
        size_t length=0;
        if(!size_field(length)||length>left)return 2;
        text.resize(length);
        if(!std::cin.read(text.data(),std::streamsize(length)))return 2;
        left-=length;
    }
    if(std::cin.peek()!=std::char_traits<char>::eof())return 2;
    try{
        const auto answer=calculate(values);
        if(answer.empty()||answer.size()>4096)return 3;
        std::cout<<answer.size()<<'\n';
        for(const auto& text:answer)
            std::cout<<text.size()<<'\n'<<text;
        return std::cout?0:4;
    }catch(const std::exception&){std::cerr<<"Calculation raised an exception.\n";return 5;}
    catch(...){return 6;}
}
