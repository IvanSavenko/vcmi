/*
 * NetworkServer.cpp, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#include "StdInc.h"
#include "NetworkServer.h"
#include "NetworkConnection.h"

static constexpr int proxyHeaderAttempts = 100;

NetworkServer::NetworkServer(INetworkServerListener & listener, NetworkContext & context)
	: context(context)
	, listener(listener)
{
}

uint16_t NetworkServer::start(uint16_t port)
{
	acceptor = std::make_shared<NetworkAcceptor>(context, boost::asio::ip::tcp::endpoint(boost::asio::ip::tcp::v4(), port));
	return startAsyncAccept();
}

void NetworkServer::startBehindProxy(uint16_t port)
{
	behindProxy = true;
	acceptor = std::make_shared<NetworkAcceptor>(context, boost::asio::ip::tcp::endpoint(boost::asio::ip::address_v4::loopback(), port));
	startAsyncAccept();
}

uint16_t NetworkServer::startAsyncAccept()
{
	auto upcomingConnection = std::make_shared<NetworkSocket>(context);
	acceptor->async_accept(*upcomingConnection, [this, upcomingConnection](const auto & ec) { connectionAccepted(upcomingConnection, ec); });
	return acceptor->local_endpoint().port();
}

void NetworkServer::connectionAccepted(std::shared_ptr<NetworkSocket> upcomingConnection, const boost::system::error_code & ec)
{
	if(ec)
	{
		throw std::runtime_error("Something wrong during accepting: " + ec.message());
	}

	logNetwork->info("We got a new connection! :)");
	if (behindProxy)
		readProxyHeader(upcomingConnection, proxyHeaderAttempts);
	else
		startConnection(upcomingConnection, "");
	startAsyncAccept();
}

void NetworkServer::startConnection(const std::shared_ptr<NetworkSocket> & socket, const std::string & proxiedAddress)
{
	auto connection = std::make_shared<NetworkConnection>(*this, socket, context);
	if (!proxiedAddress.empty())
		connection->setRemoteAddress(proxiedAddress);
	connections.insert(connection);
	connection->start();
	listener.onNewConnection(connection);
}

void NetworkServer::readProxyHeader(const std::shared_ptr<NetworkSocket> & socket, int attemptsLeft)
{
	// header is peeked first, so packets that follow it in the same segment stay in the socket for the connection
	socket->async_wait(NetworkSocket::wait_read, [this, socket, attemptsLeft](const boost::system::error_code & waitError)
	{
		if (waitError)
			return;

		static constexpr size_t maxHeaderSize = 107; // as defined by PROXY protocol v1
		std::array<char, maxHeaderSize> header;
		boost::system::error_code readError;
		size_t available = socket->receive(boost::asio::buffer(header), NetworkSocket::message_peek, readError);
		std::string_view headerView(header.data(), available);
		size_t lineEnd = headerView.find("\r\n");

		if (readError || available == 0 || (lineEnd == std::string_view::npos && (available == maxHeaderSize || attemptsLeft == 0)))
		{
			logNetwork->warn("Connection without valid PROXY header rejected");
			socket->close(readError);
			return;
		}

		if (lineEnd == std::string_view::npos)
		{
			// rest of header has not arrived yet - socket stays readable, so wait for it on timer instead
			auto timer = std::make_shared<NetworkTimer>(context, std::chrono::milliseconds(10));
			timer->async_wait([this, socket, timer, attemptsLeft](const boost::system::error_code &){ readProxyHeader(socket, attemptsLeft - 1); });
			return;
		}

		boost::asio::read(*socket, boost::asio::buffer(header, lineEnd + 2), readError);

		// PROXY TCP4 <source> <destination> <source port> <destination port>, or PROXY UNKNOWN
		std::vector<std::string> fields;
		boost::split(fields, headerView.substr(0, lineEnd), boost::is_any_of(" "));
		if (readError || fields.size() < 2 || fields[0] != "PROXY")
		{
			logNetwork->warn("Connection with invalid PROXY header rejected");
			socket->close(readError);
			return;
		}

		startConnection(socket, fields.size() >= 3 && fields[1] != "UNKNOWN" ? fields[2] : "unknown");
	});
}

void NetworkServer::onDisconnected(const std::shared_ptr<INetworkConnection> & connection, const std::string & errorMessage)
{
	logNetwork->info("Connection lost! Reason: %s", errorMessage);
	if (connections.count(connection))
	{
		connections.erase(connection);
		listener.onDisconnected(connection, errorMessage);
	}
}

void NetworkServer::receiveInternalConnection(std::shared_ptr<IInternalConnection> remoteConnection)
{
	auto localConnection = std::make_shared<InternalConnection>(*this, context);

	connections.insert(localConnection);

	localConnection->connectTo(remoteConnection);
	remoteConnection->connectTo(localConnection);

	listener.onNewConnection(localConnection);
}

void NetworkServer::onPacketReceived(const std::shared_ptr<INetworkConnection> & connection, const std::vector<std::byte> & message)
{
	listener.onPacketReceived(connection, message);
}
