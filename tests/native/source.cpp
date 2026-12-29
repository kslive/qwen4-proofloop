#include "script.hpp"
using namespace proof;
int main(int,char** argv){
    try{
        test::Suite s(argv[0]);
        auto validate=[](string_view text){validate_source("cpp","src/view.cpp",text);};
        auto ok=[&](string_view text){validate(text);s.check(true,"ordinary-cpp");};
        auto reject=[&](string_view text,string_view message){
            try{validate(text);}
            catch(const Error& e){
                string note=clean_message(e.what());
                s.check(note.find(message)!=string::npos,"specific-diagnostic-"+note);
                return;
            }
            throw Error("missing-error");
        };
        ok("// Named source file src/main.cpp\nint version = 3;");
        ok("/* system data \n #include prose */\nstd::string value=\"read write main\";");
        ok("#include \"main.hpp\" // read stage\n#include <iostream> /* not used */");
        ok("  #pragma once\r\n#include <vector>\r\n// output on stdout");
        ok("int a=1'000'000; unsigned long b=0xFF'FF;\nconst char c='\\'';");
        ok("constexpr auto t=R\"body(main() /*\n #include xyz\n */)body\";");
        ok("auto t=u8R\"(main.cpp)\"; auto end=\"//\";");
        ok("auto t=\"\\\"open\\\"\"; // a read example");
        ok("// macro explanation \\\r\n  main in another file\r\nint f(){return 2;}");
        ok("std::string mainstream; int domain; bool ready;");
        ok("/* ignored */ #include <string> /* normal */");
        ok("const char* q=\"https://example.invalid/\"; int n = 2;");
        reject("\n\nint main(){}","main in view.cpp line 3");
        reject("// note\nint x;\r\nstd::cout << 1;","cout in view.cpp line 3");
        reject("std::string local=\"read\"; read();","read in view.cpp line 1");
        reject("/* comment */\n/* another */\nint main(){}","line 3");
        reject("int ma\\\nin(){}","main in view.cpp line 1");
        reject("#include \"../bad.hpp\"","directive in view.cpp line 1");
        reject("#include <algorithm>\n #define BAD 1","line 2");
        reject("/* scope */  # include \"odd/name.hpp\"","directive");
        reject("// note\n#include <string>\n#if 0\n#endif","line 3");
        reject("const char* x=\"bad;","unclosed literal");
        reject("/* unfinished","unclosed comment");
        reject("auto x=R\"(unfinished\";","unclosed raw");
        reject("auto x=R\"(//)\"; exit(0);","identifier exit");
        reject("int y = 12'500; write();","identifier write");
        reject("int n=1;\rmain();","line 2");
        reject("int n=1;\\ \nint y;","line-continuation");
        reject("R\"BAD WIDTH(x)BAD WIDTH\";","raw-delimiter");
        reject("int x;\n%:define x 1","directive");
        std::cout<<s.passed<<" C++ source checks passed\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
