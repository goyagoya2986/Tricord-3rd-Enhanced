#ifndef HTTP_CLIENT_H
#define HTTP_CLIENT_H

#include <curl/curl.h>
#include <cstdio>
#include <map>
#include <string>

namespace Network {

struct HttpResponse {
	long statusCode = 0;
	std::string body;
	std::string date;
	std::string retryAfter;
	bool success = false;
	std::string error;
};

struct HttpRequest {
	std::string url;
	std::string method;
	std::string body;
	std::map<std::string, std::string> headers;
	long timeoutSeconds;
	// When filePath is set, the request is sent as multipart/form-data: `body` becomes the
	// "payload_json" part and the file is streamed from disk as "files[0]".
	std::string filePath;
	std::string fileName;
	std::string fileMime;
	// When set, the response body is written to this file as it arrives, and response.body stays empty.
	// That lets a large download go straight to the SD card instead of into memory.
	std::string outputPath;
};

const std::string &clientProperties();
void initHttpDefaults();
// For an upload request, *mime receives the form the caller must free with curl_mime_free()
// once the transfer is removed from its multi handle.
// For a download to a file, *file receives the open file, which the caller must fclose() when the
// transfer is done (and delete if it failed).
curl_slist *prepareTransfer(CURL *easy, const HttpRequest &request, HttpResponse &response,
                            curl_mime **mime = nullptr, FILE **file = nullptr);

class HttpClient {
  public:
	HttpResponse get(const std::string &url, const std::map<std::string, std::string> &extraHeaders = {});
	HttpResponse post(const std::string &url, const std::string &body,
	                  const std::map<std::string, std::string> &extraHeaders = {});
	HttpResponse patch(const std::string &url, const std::string &body,
	                   const std::map<std::string, std::string> &extraHeaders = {});
	HttpResponse put(const std::string &url, const std::string &body = "",
	                 const std::map<std::string, std::string> &extraHeaders = {});
	HttpResponse del(const std::string &url, const std::map<std::string, std::string> &extraHeaders = {});

	void setAuthToken(const std::string &token) { authToken = token; }
	void setTimeout(long seconds) { timeout = seconds; }

  private:
	HttpResponse perform(const std::string &url, const std::string &method, const std::string &body,
	                     const std::map<std::string, std::string> &extraHeaders);

	std::string authToken;
	long timeout = 0;
};

} // namespace Network

#endif // HTTP_CLIENT_H
