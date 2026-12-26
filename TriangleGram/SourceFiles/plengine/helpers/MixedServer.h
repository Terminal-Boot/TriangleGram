#pragma once

#define CPPHTTPLIB_OPENSSL_SUPPORT
#define CPPHTTPLIB_SSL_ENABLED
#include "httplib.h"
#include <string>

class MixedServer
{
	public:
        ~MixedServer() { delete svrssl; delete svr; }
        inline bool Init(const char* host = nullptr, const char* cert = nullptr, const char* key = nullptr) {

            _host = host && host[0] ? host : "127.0.0.1";
            _cert = cert ? cert : "";
            _key = key ? key : "";

            if (!_cert.empty() || !_key.empty()) {
                svrssl = new httplib::SSLServer(_cert.c_str(), _key.c_str());
                if (!svrssl->is_valid()) {
                    return false;
                }
            }
            else {
                svr = new httplib::Server();
            }
            return true;
        }

        inline void Listen(int port=8080) {
            (svrssl == nullptr) ? svr->listen(_host.c_str(), port) : svrssl->listen(_host.c_str(), port);
        }

        inline void Get(const std::string& pattern, httplib::Server::Handler handler) {
            svrssl == nullptr ? svr->Get(pattern, handler) : svrssl->Get(pattern, handler);
        }

        inline void Post(const std::string& pattern, httplib::Server::Handler handler) {
            svrssl == nullptr ? svr->Post(pattern, handler) : svrssl->Post(pattern, handler);
        }

        inline void Post(const std::string& pattern,
            httplib::Server::HandlerWithContentReader handler) {
            svrssl == nullptr ? svr->Post(pattern, handler) : svrssl->Post(pattern, handler);
        }

        inline void Put(const std::string& pattern, httplib::Server::Handler handler) {
            svrssl == nullptr ? svr->Put(pattern, handler) : svrssl->Put(pattern, handler);
        }

        inline void Put(const std::string& pattern,
            httplib::Server::HandlerWithContentReader handler) {
            svrssl == nullptr ? svr->Put(pattern, handler) : svrssl->Put(pattern, handler);
        }

        inline void Patch(const std::string& pattern, httplib::Server::Handler handler) {
            svrssl == nullptr ? svr->Patch(pattern, handler) : svrssl->Patch(pattern, handler);
        }

        inline void Patch(const std::string& pattern,
            httplib::Server::HandlerWithContentReader handler) {
            svrssl == nullptr ? svr->Patch(pattern, handler) : svrssl->Patch(pattern, handler);
        }

        inline void Delete(const std::string& pattern, httplib::Server::Handler handler) {
            svrssl == nullptr ? svr->Delete(pattern, handler) : svrssl->Delete(pattern, handler);
        }

        inline void Delete(const std::string& pattern,
            httplib::Server::HandlerWithContentReader handler) {
            svrssl == nullptr ? svr->Delete(pattern, handler) : svrssl->Delete(pattern, handler);
        }

	private:
		httplib::SSLServer* svrssl = nullptr;
		httplib::Server* svr = nullptr;
        std::string _host;
        std::string _cert;
        std::string _key;
};

