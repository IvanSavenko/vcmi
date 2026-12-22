/*
 * NetworkConnection.h, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#pragma once

#include "NetworkDefines.h"

// not in NetworkDefines.h - OpenSSL headers declare ENGINE type that conflicts with client code
#include <boost/asio/ssl.hpp>

using NetworkTlsStream = boost::asio::ssl::stream<NetworkSocket>;

class NetworkConnection final : public INetworkConnection, public std::enable_shared_from_this<NetworkConnection>
{
	static const int messageHeaderSize = sizeof(uint32_t);
	static const int messageMaxSize = 64 * 1024 * 1024; // arbitrary size to prevent potential massive allocation if we receive garbage input

	std::list<std::vector<std::byte>> dataToSend;
	std::shared_ptr<NetworkTlsStream> tlsStream; ///< set only for encrypted connections
	std::shared_ptr<NetworkSocket> socket; ///< for encrypted connections - underlying socket of tlsStream
	std::shared_ptr<NetworkTimer> timer;
	std::mutex writeMutex;

	NetworkBuffer readBuffer;
	NetworkContext & context;
	INetworkConnectionListener & listener;
	bool asyncWritesEnabled = false;
	bool closeRequested = false; ///< encrypted connection will be closed once all queued data is sent
	bool disconnectReported = false;
	std::string remoteAddress;

	void heartbeat();
	void onError(const std::string & message);
	void closeSocket();

	template<typename Buffer, typename Handler>
	void asyncRead(Buffer & buffer, size_t bytes, Handler && handler);
	template<typename Buffer, typename Handler>
	void asyncWrite(const Buffer & buffer, Handler && handler);

	void startReceiving();
	void onHeaderReceived(const boost::system::error_code & ec);
	void onPacketReceived(const boost::system::error_code & ec, uint32_t expectedPacketSize);

	void queuePacket(std::vector<std::byte> header, std::vector<std::byte> message);
	void doSendData();
	void onDataSent(const boost::system::error_code & ec);

	void setSocketOptions();

public:
	NetworkConnection(INetworkConnectionListener & listener, const std::shared_ptr<NetworkSocket> & socket, NetworkContext & context);
	/// Connection over TLS stream with completed handshake. All operations are performed on network thread
	NetworkConnection(INetworkConnectionListener & listener, const std::shared_ptr<NetworkTlsStream> & tlsStream, NetworkContext & context);

	void start();
	void close() override;
	void sendPacket(const std::vector<std::byte> & message) override;
	void setAsyncWritesEnabled(bool on) override;
	std::string getRemoteAddress() const override;
	void setRemoteAddress(const std::string & address);
};

class InternalConnection final : public IInternalConnection, public std::enable_shared_from_this<InternalConnection>
{
	std::weak_ptr<IInternalConnection> otherSideWeak;
	NetworkContext & context;
	INetworkConnectionListener & listener;
	bool connectionActive = false;
public:
	InternalConnection(INetworkConnectionListener & listener, NetworkContext & context);

	void receivePacket(const std::vector<std::byte> & message) override;
	void disconnect() override;
	void connectTo(std::shared_ptr<IInternalConnection> connection) override;
	void sendPacket(const std::vector<std::byte> & message) override;
	void setAsyncWritesEnabled(bool on) override;
	void close() override;
	std::string getRemoteAddress() const override;
};
