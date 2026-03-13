#include<iostream>
#include<map>

using namespace std;

class Reqprox{

public:
        string method;
        string url;
        string version;
        string cli_host;
        int cli_port;
        string dest_host;
        int dest_port;
        map<string , string> headers;
        string body;
        string pack;
};
