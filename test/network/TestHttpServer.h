/*
 * TestHttpServer.h, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#pragma once

#include "../../lib/network/NetworkInterface.h"

namespace test
{

/// Serves provided files over HTTP on localhost, on its own network thread
class TestHttpServer final : public IHttpRequestListener
{
	std::mutex filesMutex;
	std::map<std::string, std::string> files;
	std::unique_ptr<INetworkHandler> handler;
	std::unique_ptr<IHttpServer> server;
	std::thread thread;
	uint16_t port = 0;

public:
	TestHttpServer()
		: handler(INetworkHandler::createHandler())
		, server(handler->createServerHTTP(*this))
	{
		// fixed port can be taken by another process, so a few random ones are tried
		std::mt19937 random(std::random_device{}());
		for(int attempt = 0; attempt < 20 && port == 0; ++attempt)
		{
			const uint16_t candidate = std::uniform_int_distribution<uint16_t>(20000, 60000)(random);
			try
			{
				server->start(candidate, true);
				port = candidate;
			}
			catch(const std::exception &)
			{
				server = handler->createServerHTTP(*this);
			}
		}
		if(port == 0)
			throw std::runtime_error("Failed to start test HTTP server");

		thread = std::thread([this](){ handler->run(); });
	}

	~TestHttpServer()
	{
		handler->stop();
		thread.join();
	}

	/// path: path on server, e.g. "/repository.json"
	void setFile(const std::string & path, const std::string & content)
	{
		std::scoped_lock lock(filesMutex);
		files[path] = content;
	}

	std::string url(const std::string & path) const
	{
		return "http://127.0.0.1:" + std::to_string(port) + path;
	}

	HttpResponse onHttpRequest(const HttpRequest & request) override
	{
		std::scoped_lock lock(filesMutex);
		HttpResponse response;
		response.contentType = "application/octet-stream";
		if(files.count(request.path))
			response.body = files.at(request.path);
		else
			response.status = 404;
		return response;
	}
};

}
