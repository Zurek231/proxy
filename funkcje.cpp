#include<iostream>
#include<cstring>
#include<sstream>
#include<fstream>
#include<sys/socket.h>
#include<unistd.h>
#include<netdb.h>

using namespace std;

//tunnel
//podsyłanie

void tunnel(int cliSoc , int serSoc){

	char buf[4096];
	fd_set deskr;
//fd_set to bitmapa obczaj se niżej OCB:
//++=================================++
//||  deskryptory:| 0 1 2 3 4 5 6 7  ||
//||--------------+----------------- ||
//||  fd_set:     | 0 0 0 1 0 1 0 0  ||
//++=================================++

	while(true){
		FD_ZERO(&deskr);
		FD_SET(cliSoc , &deskr);
		FD_SET(serSoc , &deskr);

		int maxdes = max(cliSoc , serSoc)+1;

		int redy = select(maxdes , &deskr , NULL , NULL , NULL);

		if(redy < 0){
			if(errno == EINTR) continue;
			break;
		}

		if(FD_ISSET(cliSoc , &deskr)){
			int n = recv(cliSoc , buf , sizeof buf , 0);
			if(n <= 0) break;
			send(serSoc , buf , n , 0);
		}

		if(FD_ISSET(serSoc , &deskr)){
			int n = recv(serSoc , buf , sizeof buf , 0);
			if(n <= 0) break;
			send(cliSoc , buf , n , 0);
		}
	}
}

void sendRecv(int cliSoc , int serSoc , Reqprox req){

	send(serSoc , req.pack.c_str() , req.pack.size() , 0);

	char buf[4096];
	int n;

	while((n = recv(serSoc , buf , sizeof(buf) , 0)) > 0){
		cout.write(buf , n);
		cout<<endl;
		send(cliSoc , buf , n , 0);
	}
}

int findSer(Reqprox& req){

	addrinfo hosts{} , *ser_ptr;

	hosts.ai_family   = AF_INET;
	hosts.ai_socktype = SOCK_STREAM;

	if(0 > getaddrinfo(req.dest_host.c_str() , to_string(req.dest_port).c_str() , &hosts , &ser_ptr)){
		cout<<"getaddrinfo nie działa\n";
		return -1;
	}

	int ser_soc = socket((*ser_ptr).ai_family , (*ser_ptr).ai_socktype , (*ser_ptr).ai_protocol);
	if(0 > ser_soc){
		cout<<"Socket wychodzący ma kłopoty\n";
		freeaddrinfo(ser_ptr);
		return -2;
	}

	if(0 > connect(ser_soc , (*ser_ptr).ai_addr , (*ser_ptr).ai_addrlen)){
		cout<<"connect nie konnektuje\n";
		close(ser_soc);
		freeaddrinfo(ser_ptr);
		return-3;
	}

	freeaddrinfo(ser_ptr);
	return ser_soc;
}

void reciLen(int cliSoc , string& bodySt , int contentL , Reqprox& req){

	string body = bodySt;
	char bufer[4096];
	size_t spos = bodySt.size();

	while(spos < contentL){
		int byte = recv(cliSoc , bufer ,sizeof(bufer) , 0);
		if(byte <= 0) break;

		body.append(bufer , byte);
		spos += byte;
	}
	req.body = body;
}

void reciChun( int cliSoc , string& bodySt , Reqprox& req){
	string buffer = bodySt;
	char buf[4096];

	while(true){
		if(buffer.size() == string::npos){
			int bytes = recv(cliSoc , buf , sizeof(buf) , 0);
			if(bytes <= 0) return;
			buffer.append(buf , bytes);
			continue;
		}
		size_t pos = buffer.find("\r\n");
		string hexL = buffer.substr(0 , pos);
		buffer.erase(0 , pos+2);

		size_t chunkS = std::stoul(hexL , nullptr , 16);
		if(chunkS == 0) return;

		while(buffer.size() < chunkS+2){
			int byte = recv(cliSoc , buf , sizeof(buf) ,0);
			if(byte <= 0) return;
			buffer.append(buf , byte);
		}
		req.body.append(buffer.substr(0 , chunkS));
		buffer.erase(0 , chunkS+2);
	}
}


void parsHTTP(int cliSoc , Reqprox& req , string& bodySt , int def_port){
	//tu można zrobić coś w stylu Connection: close 

	if(req.version == "HTTP/1.0" || req.version == "HTTP/0.9"){
		cout<<"Fuck HTTP below 1.1\n";
		return;
	}

	int contentL = 0;
	bool chunked = false;

	if(req.headers.count("Content-Length"))
		contentL = stoi(req.headers["Content-Length"]);

	if(req.headers.count("Transfer-Encoding") && req.headers["Transfer-Encoding"] == "chunked")
		chunked = true;

	if(chunked) reciChun(cliSoc , bodySt , req);
        else if(contentL > 0) reciLen(cliSoc , bodySt , contentL , req);
	else req.body.clear();

	if(req.headers.count("Host")){
		const string hostHed = req.headers["Host"];
		auto colo = hostHed.find(":");

		if(colo == string::npos){
			req.dest_host = hostHed;
			req.dest_port = def_port;
		}else{
			req.dest_host = hostHed.substr(0 , colo);
			string x      = hostHed.substr(colo+1);
			req.dest_port = stoi(x);
		}
	}else{
		size_t start = req.url.find("://");
		if(start == string::npos){
			cout<<"Invalid URL\n";
			return;
		}
		size_t stop = req.url.find("/" , start+3);
		if(stop == string::npos) stop = req.url.size();

		string domain = req.url.substr(start+3 , stop);
		size_t colo = domain.find(":");

		if(colo == string::npos){
			req.dest_host = domain;
			req.dest_port = def_port;
		}else{
			req.dest_host = domain.substr(0 , colo);
			string x      = domain.substr(colo+1);
			req.dest_port = stoi(x);
		}
	}

        string note = req.method+" "+req.url+" "+req.version+"\r\n";
        for(auto& h : req.headers) note += h.first+": "+h.second+"\r\n";
        note += "\r\n"+req.body;

        req.pack = note;

        cout<<"Method: "<<req.method<<endl;
        cout<<"Url: "<<req.url<<endl;
        cout<<"Version: "<<req.version<<endl;
        cout<<"IP: "<<req.cli_host<<endl;
        cout<<"Port: "<<req.cli_port<<endl;
        cout<<"======================================\n";
        cout<<"Domain: "<<req.dest_host<<endl;
        cout<<"Dest Port: "<<req.dest_port<<endl;
        cout<<"Body:\n"<<req.body<<endl;
        cout<<"======================================\n\n\n\n";
        cout<<req.pack<<endl;
}

void parsHTTPS(int cliSoc , Reqprox& req , int def_port){

	if(req.headers.count("Host")){
		const string hostHed = req.headers["Host"];
                auto fin = hostHed.find(":");

                if(fin == string::npos){
                	req.dest_host = hostHed;
                        req.dest_port = def_port;
                }else{
                        req.dest_host = hostHed.substr(0 , fin);
                        string x      = hostHed.substr(fin+1);
                        req.dest_port = stoi(x);
                }
        }else{
                string hostu = req.url;
                size_t fin = hostu.find(":");

                if(fin == string::npos){
              		req.dest_host = hostu;
                	req.dest_port = def_port;
                }else{
                        req.dest_host = hostu.substr(0 , fin);
                        string x      = hostu.substr(fin+1);
                        req.dest_port = stoi(x);
                }
	}

	string note = req.method+" "+req.url+" "+req.version+"\r\n";
        for(auto& h : req.headers) note += h.first+": "+h.second+"\r\n";
        note += "\r\n"+req.body;

        req.pack = note;

        cout<<"Method: "<<req.method<<endl;
        cout<<"Url: "<<req.url<<endl;
        cout<<"Version: "<<req.version<<endl;
        cout<<"IP: "<<req.cli_host<<endl;
        cout<<"Port: "<<req.cli_port<<endl;
        cout<<"======================================\n";
        cout<<"Domain: "<<req.dest_host<<endl;
        cout<<"Dest Port: "<<req.dest_port<<endl;
        cout<<"Body:\n"<<req.body<<endl;
        cout<<"======================================\n\n\n\n";
        cout<<req.pack<<endl;
}

int pars(int cliSoc , Reqprox& req , string& bodySt){
	char buf[4096];
	string packs  = "";
	string titles = "";

	while(true){
		memset(buf , 0 , sizeof(buf));

		int bytes = recv(cliSoc , buf , 4096 , 0);
		if(bytes <= 0) break;

		packs.append(buf , bytes);

		if(packs.find("\r\n\r\n") != string::npos){
			size_t pos = packs.find("\r\n\r\n");
			titles = packs.substr(0 , pos);
			bodySt = packs.substr(pos+4);
			break;
		}
	}
	istringstream stream(titles);
	string line;

	getline(stream , line);

	if(!line.empty() && line.back() == '\r') line.pop_back();

	istringstream linestream(line);
	string mathod , url , version;
	linestream >> req.method >> req.url >> req.version;

	while(getline(stream , line)){
		if(!line.empty() && line.back() == '\r') line.pop_back();
		if(line.empty()) break;

		auto colon = line.find(":");
		if(colon == string::npos) continue;

		string headName = line.substr(0 , colon);
		string headVal  = line.substr(colon+1);

		if(headVal.size() > 0 && headVal[0]) headVal.erase(0 , 1);

		req.headers[headName] = headVal;
	}

	if (req.method == "CONNECT") return 443;

	return 80;
}
