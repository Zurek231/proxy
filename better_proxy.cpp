
//przekmiń se dobrze jak ułożenie funkcji w ifo poukładać itd

#include"klasy.h"
#include<iostream>
#include"funkcje.cpp"
#include<netdb.h>
#include<arpa/inet.h>
#include<map>
#include<cstring>

using namespace std;

int main(){
	int lis = socket(AF_INET , SOCK_STREAM , 0);

	sockaddr_in prox {};
	prox.sin_family = AF_INET;
	prox.sin_port   = htons(40000);
	inet_pton(AF_INET , "0.0.0.0" , &prox.sin_addr);

	bind(lis , (sockaddr*)&prox , sizeof(prox));

	listen(lis , SOMAXCONN);

	while(true){
		sockaddr_in cli;
		socklen_t cliSi = sizeof(cli);
		char host[NI_MAXHOST];
		char svc[NI_MAXSERV];

		Reqprox req;

		int cliSoc = accept(lis, (sockaddr*)&cli , &cliSi);

		memset(host , 0 , NI_MAXHOST);
		memset(svc , 0 , NI_MAXSERV);

		getnameinfo((sockaddr*)&cli , sizeof(cli) , host , NI_MAXHOST , svc , NI_MAXSERV , 0);

		req.cli_host = host;
		req.cli_port = atoi(svc);

        	string bodySt = "";

		int def_port = pars(cliSoc , req , bodySt);

		if( def_port == 443 ){
			cout<<"Machina ruszyła\n";
			parsHTTPS(cliSoc , req , def_port);
			int serSoc = findSer(req);
			send(cliSoc , "HTTP/1.1 200 Connection Established\r\n\r\n" , 39 , 0);
			tunnel(cliSoc , serSoc);

		}else{
			cout<<"Machina ruszyła\n";
			parsHTTP(cliSoc , req , bodySt , def_port);
			int serSoc = findSer(req);
			sendRecv(cliSoc , serSoc , req);
		}

	}

	return 69;
}
