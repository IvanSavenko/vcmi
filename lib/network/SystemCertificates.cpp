/*
 * SystemCertificates.cpp, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#include "StdInc.h"
#include "SystemCertificates.h"

#include "NetworkConnection.h"

#ifdef VCMI_ANDROID
#include "../CAndroidVMHelper.h"
#endif

#ifdef VCMI_WINDOWS
#include <wincrypt.h>
#endif

#ifdef VCMI_APPLE
#include <Security/Security.h>
#endif

// Let's Encrypt roots, used by vcmi.eu services. Windows downloads missing roots only on demand, which OpenSSL can not trigger
static const char * letsEncryptRoots = R"(
-----BEGIN CERTIFICATE-----
MIIFazCCA1OgAwIBAgIRAIIQz7DSQONZRGPgu2OCiwAwDQYJKoZIhvcNAQELBQAw
TzELMAkGA1UEBhMCVVMxKTAnBgNVBAoTIEludGVybmV0IFNlY3VyaXR5IFJlc2Vh
cmNoIEdyb3VwMRUwEwYDVQQDEwxJU1JHIFJvb3QgWDEwHhcNMTUwNjA0MTEwNDM4
WhcNMzUwNjA0MTEwNDM4WjBPMQswCQYDVQQGEwJVUzEpMCcGA1UEChMgSW50ZXJu
ZXQgU2VjdXJpdHkgUmVzZWFyY2ggR3JvdXAxFTATBgNVBAMTDElTUkcgUm9vdCBY
MTCCAiIwDQYJKoZIhvcNAQEBBQADggIPADCCAgoCggIBAK3oJHP0FDfzm54rVygc
h77ct984kIxuPOZXoHj3dcKi/vVqbvYATyjb3miGbESTtrFj/RQSa78f0uoxmyF+
0TM8ukj13Xnfs7j/EvEhmkvBioZxaUpmZmyPfjxwv60pIgbz5MDmgK7iS4+3mX6U
A5/TR5d8mUgjU+g4rk8Kb4Mu0UlXjIB0ttov0DiNewNwIRt18jA8+o+u3dpjq+sW
T8KOEUt+zwvo/7V3LvSye0rgTBIlDHCNAymg4VMk7BPZ7hm/ELNKjD+Jo2FR3qyH
B5T0Y3HsLuJvW5iB4YlcNHlsdu87kGJ55tukmi8mxdAQ4Q7e2RCOFvu396j3x+UC
B5iPNgiV5+I3lg02dZ77DnKxHZu8A/lJBdiB3QW0KtZB6awBdpUKD9jf1b0SHzUv
KBds0pjBqAlkd25HN7rOrFleaJ1/ctaJxQZBKT5ZPt0m9STJEadao0xAH0ahmbWn
OlFuhjuefXKnEgV4We0+UXgVCwOPjdAvBbI+e0ocS3MFEvzG6uBQE3xDk3SzynTn
jh8BCNAw1FtxNrQHusEwMFxIt4I7mKZ9YIqioymCzLq9gwQbooMDQaHWBfEbwrbw
qHyGO0aoSCqI3Haadr8faqU9GY/rOPNk3sgrDQoo//fb4hVC1CLQJ13hef4Y53CI
rU7m2Ys6xt0nUW7/vGT1M0NPAgMBAAGjQjBAMA4GA1UdDwEB/wQEAwIBBjAPBgNV
HRMBAf8EBTADAQH/MB0GA1UdDgQWBBR5tFnme7bl5AFzgAiIyBpY9umbbjANBgkq
hkiG9w0BAQsFAAOCAgEAVR9YqbyyqFDQDLHYGmkgJykIrGF1XIpu+ILlaS/V9lZL
ubhzEFnTIZd+50xx+7LSYK05qAvqFyFWhfFQDlnrzuBZ6brJFe+GnY+EgPbk6ZGQ
3BebYhtF8GaV0nxvwuo77x/Py9auJ/GpsMiu/X1+mvoiBOv/2X/qkSsisRcOj/KK
NFtY2PwByVS5uCbMiogziUwthDyC3+6WVwW6LLv3xLfHTjuCvjHIInNzktHCgKQ5
ORAzI4JMPJ+GslWYHb4phowim57iaztXOoJwTdwJx4nLCgdNbOhdjsnvzqvHu7Ur
TkXWStAmzOVyyghqpZXjFaH3pO3JLF+l+/+sKAIuvtd7u+Nxe5AW0wdeRlN8NwdC
jNPElpzVmbUq4JUagEiuTDkHzsxHpFKVK7q4+63SM1N95R1NbdWhscdCb+ZAJzVc
oyi3B43njTOQ5yOf+1CceWxG1bQVs5ZufpsMljq4Ui0/1lvh+wjChP4kqKOJ2qxq
4RgqsahDYVvTH9w7jXbyLeiNdd8XM2w9U/t7y0Ff/9yi0GE44Za4rF2LN9d11TPA
mRGunUHBcnWEvgJBQl9nJEiU0Zsnvgc/ubhPgXRR4Xq37Z0j4r7g1SgEEzwxA57d
emyPxgcYxn/eR44/KJ4EBs+lVDR3veyJm+kXQ99b21/+jh5Xos1AnX5iItreGCc=
-----END CERTIFICATE-----
-----BEGIN CERTIFICATE-----
MIICGzCCAaGgAwIBAgIQQdKd0XLq7qeAwSxs6S+HUjAKBggqhkjOPQQDAzBPMQsw
CQYDVQQGEwJVUzEpMCcGA1UEChMgSW50ZXJuZXQgU2VjdXJpdHkgUmVzZWFyY2gg
R3JvdXAxFTATBgNVBAMTDElTUkcgUm9vdCBYMjAeFw0yMDA5MDQwMDAwMDBaFw00
MDA5MTcxNjAwMDBaME8xCzAJBgNVBAYTAlVTMSkwJwYDVQQKEyBJbnRlcm5ldCBT
ZWN1cml0eSBSZXNlYXJjaCBHcm91cDEVMBMGA1UEAxMMSVNSRyBSb290IFgyMHYw
EAYHKoZIzj0CAQYFK4EEACIDYgAEzZvVn4CDCuwJSvMWSj5cz3es3mcFDR0HttwW
+1qLFNvicWDEukWVEYmO6gbf9yoWHKS5xcUy4APgHoIYOIvXRdgKam7mAHf7AlF9
ItgKbppbd9/w+kHsOdx1ymgHDB/qo0IwQDAOBgNVHQ8BAf8EBAMCAQYwDwYDVR0T
AQH/BAUwAwEB/zAdBgNVHQ4EFgQUfEKWrt5LSDv6kviejM9ti6lyN5UwCgYIKoZI
zj0EAwMDaAAwZQIwe3lORlCEwkSHRhtFcP9Ymd70/aTSVaYgLXTWNLxBo1BfASdW
tL4ndQavEi51mI38AjEAi/V3bNTIZargCyzuFJ0nN6T5U6VR5CmD1/iQMVtCnwr1
/q4AaOeMSQ+2b1tbFfLn
-----END CERTIFICATE-----
)";

const std::string & SystemCertificates::getCertificatesPEM()
{
	static const std::string result = []() -> std::string
	{
#ifdef VCMI_ANDROID
		// OpenSSL can't read Android certificate store, so it is provided by Java code
		CAndroidVMHelper envHelper;
		return envHelper.callStaticStringMethod(CAndroidVMHelper::NATIVE_METHODS_DEFAULT_CLASS, "getSystemCACertificates");
#else
		return {};
#endif
	}();
	return result;
}

const std::string & SystemCertificates::getCertificatesPath()
{
	static const std::string result = []() -> std::string
	{
#if defined(VCMI_XDG) && !defined(VCMI_ANDROID)
		// same convention as OpenSSL, allows testing against servers with certificates from custom authority
		if(const char * overridePath = std::getenv("SSL_CERT_FILE"))
			return overridePath;

		// CA bundle path built into libraries belongs to the build machine, which may differ from the system we run on (e.g. in AppImage)
		static const std::array<const char *, 5> caBundleLocations = {
			"/etc/ssl/certs/ca-certificates.crt", // Debian, Ubuntu, Arch, Gentoo
			"/etc/pki/tls/certs/ca-bundle.crt", // Fedora, RHEL
			"/etc/ssl/ca-bundle.pem", // openSUSE
			"/etc/pki/ca-trust/extracted/pem/tls-ca-bundle.pem", // CentOS
			"/etc/ssl/cert.pem", // Alpine, BSD
		};

		for(const auto * location : caBundleLocations)
			if(boost::filesystem::exists(location))
				return location;

		logNetwork->warn("CA certificates bundle not found");
#endif
		return {};
	}();
	return result;
}

static void addPEMCertificates(SSL_CTX * context, const std::string & pem)
{
	std::unique_ptr<BIO, decltype(&BIO_free)> bio(BIO_new_mem_buf(pem.data(), static_cast<int>(pem.size())), &BIO_free);
	X509_STORE * store = SSL_CTX_get_cert_store(context);

	while(X509 * certificate = PEM_read_bio_X509(bio.get(), nullptr, nullptr, nullptr))
	{
		X509_STORE_add_cert(store, certificate);
		X509_free(certificate);
	}
	// reading stops on end of data, which leaves an error in OpenSSL error queue
	ERR_clear_error();
}

#ifdef VCMI_WINDOWS
static void addWindowsCertificates(SSL_CTX * context)
{
	HCERTSTORE systemStore = CertOpenSystemStoreW(0, L"ROOT");
	if(!systemStore)
	{
		logNetwork->error("Failed to open system certificate store!");
		return;
	}

	X509_STORE * store = SSL_CTX_get_cert_store(context);
	PCCERT_CONTEXT systemCertificate = nullptr;
	while((systemCertificate = CertEnumCertificatesInStore(systemStore, systemCertificate)))
	{
		const unsigned char * data = systemCertificate->pbCertEncoded;
		X509 * certificate = d2i_X509(nullptr, &data, systemCertificate->cbCertEncoded);
		if(certificate)
		{
			X509_STORE_add_cert(store, certificate);
			X509_free(certificate);
		}
	}
	CertCloseStore(systemStore, 0);
}
#endif

#ifdef VCMI_APPLE
/// Replaces OpenSSL verification with system one, since system certificates can not be exported on iOS
static int verifyWithSecTrust(X509_STORE_CTX * storeContext, void *)
{
	auto * ssl = static_cast<SSL *>(X509_STORE_CTX_get_ex_data(storeContext, SSL_get_ex_data_X509_STORE_CTX_idx()));
	const char * hostname = ssl ? SSL_get_servername(ssl, TLSEXT_NAMETYPE_host_name) : nullptr;
	if(!hostname)
		return 0;

	CFMutableArrayRef chain = CFArrayCreateMutable(kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks);
	auto appendCertificate = [chain](X509 * certificate)
	{
		unsigned char * der = nullptr;
		int length = i2d_X509(certificate, &der);
		if(length <= 0)
			return;
		CFDataRef data = CFDataCreate(kCFAllocatorDefault, der, length);
		OPENSSL_free(der);
		SecCertificateRef secCertificate = SecCertificateCreateWithData(kCFAllocatorDefault, data);
		CFRelease(data);
		if(secCertificate)
		{
			CFArrayAppendValue(chain, secCertificate);
			CFRelease(secCertificate);
		}
	};

	// server certificate must be first, followed by intermediates sent by server
	X509 * leaf = X509_STORE_CTX_get0_cert(storeContext);
	appendCertificate(leaf);
	STACK_OF(X509) * untrusted = X509_STORE_CTX_get0_untrusted(storeContext);
	for(int i = 0; untrusted && i < sk_X509_num(untrusted); ++i)
		if(X509_cmp(sk_X509_value(untrusted, i), leaf) != 0)
			appendCertificate(sk_X509_value(untrusted, i));

	CFStringRef host = CFStringCreateWithCString(kCFAllocatorDefault, hostname, kCFStringEncodingUTF8);
	SecPolicyRef policy = SecPolicyCreateSSL(true, host);
	SecTrustRef trust = nullptr;
	bool trusted = false;

	if(SecTrustCreateWithCertificates(chain, policy, &trust) == errSecSuccess)
	{
		if(__builtin_available(macOS 10.14, iOS 12.0, *))
		{
			trusted = SecTrustEvaluateWithError(trust, nullptr);
		}
		else
		{
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
			SecTrustResultType result;
			trusted = SecTrustEvaluate(trust, &result) == errSecSuccess && (result == kSecTrustResultProceed || result == kSecTrustResultUnspecified);
#pragma clang diagnostic pop
		}
		CFRelease(trust);
	}

	CFRelease(policy);
	CFRelease(host);
	CFRelease(chain);

	if(!trusted)
		X509_STORE_CTX_set_error(storeContext, X509_V_ERR_CERT_UNTRUSTED);
	return trusted ? 1 : 0;
}
#endif

void SystemCertificates::configureContext(boost::asio::ssl::context & context)
{
	SSL_CTX * nativeContext = context.native_handle();
	SSL_CTX_set_min_proto_version(nativeContext, TLS1_2_VERSION);
	context.set_verify_mode(boost::asio::ssl::verify_peer);

#ifdef VCMI_APPLE
	SSL_CTX_set_cert_verify_callback(nativeContext, &verifyWithSecTrust, nullptr);
#else
	if(!getCertificatesPEM().empty())
		addPEMCertificates(nativeContext, getCertificatesPEM());
	else if(!getCertificatesPath().empty())
		SSL_CTX_load_verify_locations(nativeContext, getCertificatesPath().c_str(), nullptr);
	else
		SSL_CTX_set_default_verify_paths(nativeContext);

#ifdef VCMI_WINDOWS
	addWindowsCertificates(nativeContext);
#endif
	addPEMCertificates(nativeContext, letsEncryptRoots);
#endif
}
