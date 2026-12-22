/*
 * HttpServer.cpp, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#include "StdInc.h"
#include "HttpServer.h"

#include "../logging/CLogger.h"

namespace beast = boost::beast;
namespace http = beast::http;
using tcp = boost::asio::ip::tcp;

static std::string urlDecode(std::string_view input)
{
	std::string result;
	result.reserve(input.size());
	for (size_t i = 0; i < input.size(); ++i)
	{
		if (input[i] == '+')
			result += ' ';
		else if (input[i] == '%' && i + 2 < input.size() && std::isxdigit(static_cast<unsigned char>(input[i + 1])) && std::isxdigit(static_cast<unsigned char>(input[i + 2])))
		{
			result += static_cast<char>(std::stoi(std::string(input.substr(i + 1, 2)), nullptr, 16));
			i += 2;
		}
		else
			result += input[i];
	}
	return result;
}

std::map<std::string, std::string> HttpUtils::parseQuery(std::string_view query)
{
	std::map<std::string, std::string> result;
	std::vector<std::string> parts;
	boost::split(parts, query, boost::is_any_of("&"));
	for (const auto & part : parts)
	{
		auto eq = part.find('=');
		if (eq != std::string::npos)
			result.emplace(urlDecode(part.substr(0, eq)), urlDecode(part.substr(eq + 1)));
	}
	return result;
}

std::string HttpUtils::urlEncode(std::string_view input)
{
	static constexpr std::string_view digits = "0123456789ABCDEF";
	std::string result;
	for (unsigned char c : input)
	{
		if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~')
			result += static_cast<char>(c);
		else
		{
			result += '%';
			result += digits[c >> 4];
			result += digits[c & 0xf];
		}
	}
	return result;
}

HttpServer::HttpServer(IHttpRequestListener & listener, NetworkContext & context)
	: listener(listener)
	, context(context)
{
}

HttpServer::~HttpServer()
{
	if (acceptor && acceptor->is_open())
		acceptor->close();
}

void HttpServer::start(uint16_t port, bool localhostOnly)
{
	tcp::endpoint ep = localhostOnly ? tcp::endpoint{boost::asio::ip::address_v4::loopback(), port} : tcp::endpoint{tcp::v6(), port};

	acceptor = std::make_unique<NetworkAcceptor>(context);
	acceptor->open(ep.protocol());
	acceptor->set_option(tcp::acceptor::reuse_address(true));
	if (!localhostOnly)
		acceptor->set_option(boost::asio::ip::v6_only(false));
	acceptor->bind(ep);
	acceptor->listen();

	doAccept();
	logNetwork->info("HTTP server started on port %d", port);
}

void HttpServer::doAccept()
{
	acceptor->async_accept([this](boost::system::error_code ec, tcp::socket socket)
	{
		// acceptor was closed in destructor, `this` is gone
		if (ec == boost::asio::error::operation_aborted)
			return;

		if (!ec)
		{
			auto stream = std::make_shared<beast::tcp_stream>(std::move(socket));
			auto buffer = std::make_shared<beast::flat_buffer>();
			auto req = std::make_shared<Request>();

			http::async_read(*stream, *buffer, *req, [this, stream, buffer, req](boost::system::error_code readEc, std::size_t)
			{
				if (readEc)
				{
					logNetwork->error("HTTP read error: %s", readEc.message());
					return;
				}
				auto res = std::make_shared<Response>(handleRequest(*req, *stream));
				http::async_write(*stream, *res, [stream, res](boost::system::error_code, std::size_t)
				{
					beast::error_code shutdownEc;
					stream->socket().shutdown(tcp::socket::shutdown_send, shutdownEc);
				});
			});
		}
		doAccept();
	});
}

HttpServer::Response HttpServer::handleRequest(const Request & req, beast::tcp_stream & stream)
{
	HttpRequest request;
	request.method = std::string(req.method_string());

	std::string_view target(req.target().data(), req.target().size());
	auto qpos = target.find('?');
	request.path = target.substr(0, qpos);
	if (qpos != std::string_view::npos)
		request.query = HttpUtils::parseQuery(target.substr(qpos + 1));

	boost::system::error_code endpointEc;
	auto endpoint = stream.socket().remote_endpoint(endpointEc);
	request.clientAddress = endpointEc ? "unknown" : endpoint.address().to_string();

	// behind a reverse proxy on the same machine every request comes from loopback
	if (!endpointEc && endpoint.address().is_loopback() && !req["X-Real-IP"].empty())
		request.clientAddress = std::string(req["X-Real-IP"]);

	if (boost::starts_with(std::string(req[http::field::content_type]), "application/x-www-form-urlencoded"))
		request.form = HttpUtils::parseQuery(req.body());

	for (const auto & field : req)
		request.headers[boost::algorithm::to_lower_copy(std::string(field.name_string()))] = std::string(field.value());

	request.userAgent = std::string(req[http::field::user_agent]);
	if (request.userAgent.empty())
		request.userAgent = "unknown";

	// query is not logged - it may contain personal data, such as reply of sign-in provider
	logNetwork->info("HTTP Request: %s %s from %s (User-Agent: %s)", request.method, request.path, request.clientAddress, request.userAgent);

	HttpResponse response;
	try
	{
		response = listener.onHttpRequest(request);
	}
	catch (const std::exception & e)
	{
		logNetwork->error("Error handling HTTP request: %s", e.what());
		response = {500, R"({"error":"Internal Server Error"})"};
	}

	Response res{static_cast<http::status>(response.status), req.version()};
	res.set(http::field::server, "VCMI");
	res.set(http::field::content_type, response.contentType);
	for (const auto & header : response.headers)
		res.set(header.first, header.second);
	res.keep_alive(false);
	res.body() = std::move(response.body);
	res.prepare_payload();
	return res;
}
