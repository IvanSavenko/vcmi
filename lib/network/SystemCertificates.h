/*
 * SystemCertificates.h, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#pragma once

namespace boost::asio::ssl
{
class context;
}

/// Access to certificates of trusted certificate authorities of the operating system
namespace SystemCertificates
{
/// PEM-encoded certificates on platforms where TLS libraries can not read certificate store of the system, empty otherwise
DLL_LINKAGE const std::string & getCertificatesPEM();

/// Path to certificate bundle on platforms where its location may differ from the build machine, empty otherwise
DLL_LINKAGE const std::string & getCertificatesPath();

/// Configures TLS client context to verify servers against certificates trusted by the system
void configureContext(boost::asio::ssl::context & context);
}
