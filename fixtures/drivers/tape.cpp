// Trusted driver for synthetic C++20 tasks. The candidate implements simulate.
#include <iostream>
#include <string>
#include <vector>
std::vector<std::string> simulate(const std::vector<std::string>&);

int main(){
    std::ios::sync_with_stdio(false);
    std::string line;
    while(std::getline(std::cin,line)){
        std::vector<std::string> input;
        size_t at=0;
        for(;;){
            size_t end=line.find('\t',at);
            input.push_back(line.substr(at,end-at));
            if(end==std::string::npos)break;
            at=end+1;
        }
        auto output=simulate(input);
        std::cout<<"!";
        for(const auto& item:output){
            if(item.find_first_of("\t\r\n")!=std::string::npos||item.find('\0')!=std::string::npos)return 3;
            std::cout<<'\t'<<item;
        }
        std::cout<<'\n';
    }
}
