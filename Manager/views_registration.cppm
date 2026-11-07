// Copyright (c) 2026, Fuze.page
// Fuze Human-oriented License v1
module;
// #include "views_registration.hpp"
#include <boost/beast/http/status.hpp>
#include <boost/json.hpp>
// #include "Request.hpp"
#include <sodium.h>
#include <iostream>
export module Mediaboard.Manager.Views_registration;

import FuzeHttp.Core;
import FuzeHttp.PermissionObject;
import FuzeHttp.Request;
import FuzeHttp.Response;
import Mediaboard.Manager.State;

using namespace FuzeHttp;

export namespace Mediaboard::Manager {
FuzeHttp::Response requestNewAccountParameters(State* state, FuzeHttp::Request req) {
	boost::json::string username_j;
	std::optional<std::string> invite_key;
	try {
		username_j = req.json().at("username").as_string();
		if (boost::json::object::const_iterator invite_key_it = req.json().find("invite"); invite_key_it != req.json().end())
			invite_key = req.json().at("invite").as_string().c_str();
	}
	catch(const std::exception& e) {
		return FuzeHttp::Response{.status = http::status::internal_server_error, .error_message = std::format("[registerAccount] {}", e.what())};
	}
	std::string username = std::string(username_j);
	if (username.length() >  Account::MAX_USERNAME)
		return FuzeHttp::Response{.status = http::status::bad_request, .error_message = std::format("Username length {} is over the limit of {}", username.length(),  Account::MAX_USERNAME)};
	else if (username.empty())
		return FuzeHttp::Response{.status = http::status::bad_request, .error_message = std::string("Username cannot be empty")};
	// TODO check for bad characters in username
	// Note: closed registration is required for resistance to account enumeration attacks.
	if (invite_key) {
		int granted_group = state->getGrantedGroupIdFromInvite(invite_key.value());
		if (granted_group == static_cast<int>(BUILTIN_GROUPS::PUBLIC)) {
			return FuzeHttp::Response{
				.status = http::status::bad_request,
				.body = "This invite link is invalid. It may have expired, or it might never had existed to begin with."
			};
		}
	}

	unsigned char intermediate_salt[crypto_pwhash_SALTBYTES];
	randombytes_buf(intermediate_salt, crypto_pwhash_SALTBYTES);
	char intermediate_salt_base64[sodium_base64_ENCODED_LEN(crypto_pwhash_SALTBYTES, sodium_base64_VARIANT_URLSAFE)];
	sodium_bin2base64(
		intermediate_salt_base64, sizeof intermediate_salt_base64,
		intermediate_salt, crypto_pwhash_SALTBYTES,
		sodium_base64_VARIANT_URLSAFE
	);
	std::string intermediate_salt_base64_str = intermediate_salt_base64;
	std::cout << "intermediate_salt_base64: " << intermediate_salt_base64_str << std::endl;
	unsigned char salt[crypto_pwhash_SALTBYTES];
	crypto_generichash(
		salt, crypto_pwhash_SALTBYTES,
		reinterpret_cast<const unsigned char*>(username.c_str()), username.length(),
					   reinterpret_cast<const unsigned char*>(intermediate_salt_base64_str.c_str()), intermediate_salt_base64_str.length()
	);
	char salt_base64[sodium_base64_ENCODED_LEN(crypto_pwhash_SALTBYTES, sodium_base64_VARIANT_URLSAFE)];
	sodium_bin2base64(
		salt_base64, sodium_base64_ENCODED_LEN(crypto_pwhash_SALTBYTES, sodium_base64_VARIANT_URLSAFE),
					  salt, crypto_pwhash_SALTBYTES,
				   sodium_base64_VARIANT_URLSAFE
	);
	return FuzeHttp::Response{
		.status = http::status::ok,
		.json = {{
			{ "intermediate_salt_base64", intermediate_salt_base64 },
			{ "salt_base64", salt_base64 },
			{ "password_hash_length", crypto_pwhash_STRBYTES },
			{ "pwhash_opslimit", state->client_pwhash_opslimit },
			{ "pwhash_memlimit", state->client_pwhash_memlimit }
		}}
	};
}

FuzeHttp::Response createNewAccount(State* state, FuzeHttp::Request req) {
	boost::json::string username_j, password_hash_base64, intermediate_salt_base64;
	std::optional<std::string> invite_key;
	std::optional<int> invite_granted_group_id;
	std::cout << "createNewAccount called" << std::endl;
	try {
		username_j = req.json().at("username").as_string();
		intermediate_salt_base64 = req.json().at("intermediate_salt_base64").as_string();
		password_hash_base64 = req.json().at("password_hash_base64").as_string();
		if (boost::json::object::const_iterator invite_key_it = req.json().find("invite"); invite_key_it != req.json().end())
			invite_key = req.json().at("invite").as_string().c_str();
	}
	catch(const std::exception& e) {
		std::cerr << "JSON error" << std::endl;
		return FuzeHttp::Response{.status = http::status::bad_request, .error_message = std::format("[registerAccount] {}", e.what())};
	}
	std::string username = std::string(username_j);
	if (username.length() > Account::MAX_USERNAME)
		return FuzeHttp::Response{.status = http::status::bad_request, .error_message = std::format("Username length {} is over the limit of {}", username.length(),  Account::MAX_USERNAME)};
	else if (password_hash_base64.size() > 500)
		return FuzeHttp::Response{.status = http::status::bad_request, .error_message = std::format("password_hash_base64 length {} is over the limit of 500", password_hash_base64.size())};
	else if (username.empty())
		return FuzeHttp::Response{.status = http::status::bad_request, .error_message = std::string("Username cannot be empty")};
	else if (state->accountExists(username.data()))
		return FuzeHttp::Response{.status = http::status::bad_request, .error_message = std::string("There already exists an account with this username.")};

	if (invite_key) {
		invite_granted_group_id = state->getGrantedGroupIdFromInvite(invite_key.value());
		if (invite_granted_group_id == static_cast<int>(BUILTIN_GROUPS::PUBLIC)) {
			return FuzeHttp::Response{
				.status = http::status::bad_request,
				.body = "This invite link is invalid. It may have expired, or it might never had existed to begin with."
			};
		}
	}

	char password_hash_hash_base64[sodium_base64_ENCODED_LEN(crypto_generichash_BYTES, sodium_base64_VARIANT_URLSAFE)];
	FuzeHttp::generatePasswordHashHashBase64(
		password_hash_hash_base64, sizeof password_hash_hash_base64,
		password_hash_base64.c_str(), password_hash_base64.size()
	);

	int account_id;
	try {
		account_id = state->createAccount(username, std::move(password_hash_hash_base64), intermediate_salt_base64.c_str());
		if (invite_granted_group_id) {
			std::cout << "add user to group " << invite_granted_group_id.value() << std::endl;
			state->addAccountToGroup(account_id, invite_granted_group_id.value());
			//if (invite_granted_group_id.value() == static_cast<int>(BUILTIN_GROUPS::OWNER))
			//	state->db->setOwner(user_id);
		}
	}
	catch(const std::exception& e) {
		std::cout << "createAccount error" << std::endl;
		return FuzeHttp::Response{.status = http::status::internal_server_error, .error_message = std::format("[createNewAccount] {}", e.what())};
	}
	Client client = state->createClient(account_id);
	std::cout << "Created account " << username << std::endl;
	std::string session_id_base64 = state->createSession(client.id);
	return FuzeHttp::Response{
		.status = http::status::created,
		.headers = {{{"Set-Cookie", FuzeHttp::formatCookie(session_id_base64)}}}
	};
}

FuzeHttp::Response requestLoginParameters(State* state, FuzeHttp::Request req) {
	boost::json::string username_j;
	try {
		username_j = req.json().at("username").as_string();
	}
	catch(const std::exception& e) {
		return FuzeHttp::Response{.status = http::status::internal_server_error, .error_message = std::format("[requestLoginParameters] {}", e.what())};
	}
	std::string username = std::string(username_j);
	if (username.length() >  Account::MAX_USERNAME)
		return FuzeHttp::Response{.status = http::status::bad_request, .error_message = std::format("Username length {} is over the limit of {}", username.length(),  Account::MAX_USERNAME)};
	else if (username.empty())
		return FuzeHttp::Response{.status = http::status::bad_request, .error_message = std::string("Username cannot be empty")};

	// unsigned char intermediate_salt[crypto_pwhash_SALTBYTES];
	char salt_base64[sodium_base64_ENCODED_LEN(crypto_pwhash_SALTBYTES, sodium_base64_VARIANT_URLSAFE)];
	FuzeHttp::getSaltBase64(state, username, salt_base64);
	boost::json::object json = {
		{ "salt_base64", salt_base64 },
		{ "password_hash_length", crypto_pwhash_STRBYTES },
		{ "pwhash_opslimit", state->client_pwhash_opslimit },
		{ "pwhash_memlimit", state->client_pwhash_memlimit }
	};
	return FuzeHttp::Response{.status = http::status::ok, .json = std::move(json)};
}

FuzeHttp::Response login(State* state, FuzeHttp::Request req) {
	boost::json::string username_j, password_hash_base64;
	bool stay_logged_in;
	std::cout << "login called" << std::endl;
	try {
		username_j = req.json().at("username").as_string();
		password_hash_base64 = req.json().at("password_hash_base64").as_string();
		stay_logged_in = req.json().at("stay_logged_in").as_bool();
	}
	catch(const std::exception& e) {
		std::cout << "JSON error" << std::endl;
		return FuzeHttp::Response{.status = http::status::bad_request, .error_message = std::format("[login] {}", e.what())};
	}
	std::string username = std::string(username_j);
	if (username.length() >  Account::MAX_USERNAME)
		return FuzeHttp::Response{.status = http::status::bad_request, .error_message = std::format("Username length {} is over the limit of {}", username.length(),  Account::MAX_USERNAME)};
	else if (username.empty())
		return FuzeHttp::Response{.status = http::status::bad_request, .error_message = std::string("Username cannot be empty")};

	char password_hash_hash_base64[sodium_base64_ENCODED_LEN(crypto_generichash_BYTES, sodium_base64_VARIANT_URLSAFE)];
	FuzeHttp::generatePasswordHashHashBase64(
		password_hash_hash_base64, sizeof password_hash_hash_base64,
		password_hash_base64.c_str(), password_hash_base64.size()
	);
	std::optional<int> account_id = state->getIdFromUsername(username);
	if (account_id && state->accountMatchesPassword(account_id.value(), password_hash_hash_base64)) {
		std::string session_id_base64;
		try {
			session_id_base64 = state->createSession(state->getClientFromAccountId(account_id.value()).id); // Add session so client can authenticate via browser cookie
		}
		catch(const std::exception& e) {
			std::string error_text = std::format("[login] {}", e.what());
			std::cout << error_text << std::endl;
			return FuzeHttp::Response{.status = http::status::bad_request, .error_message = error_text};
		}
		const std::string cookie = stay_logged_in ? FuzeHttp::formatCookie(session_id_base64, (int)std::chrono::duration_cast<std::chrono::seconds>(std::chrono::days(90)).count()) : FuzeHttp::formatCookie(session_id_base64);
		return FuzeHttp::Response{
			.status = http::status::accepted,
			.headers = FuzeHttp::Headers{{"Set-Cookie", cookie}}
		};
	}
	else {
		return FuzeHttp::Response{
			.status = http::status::unauthorized,
			.error_message = std::string("Password is incorrect or the user doesn't exist.")
		};
	}
}

FuzeHttp::Response logout(State* state, FuzeHttp::Request req) {
	auto cookie_header = req.message.find("Cookie");
	if (cookie_header == req.message.end())
		return {};
	std::string cookie = cookie_header->value();
	std::string session_id_base64 = cookie.substr(cookie.find("=")+1);

	return FuzeHttp::Response{
		.status = http::status::created,
		.headers = {{{"Set-Cookie", FuzeHttp::formatCookie(session_id_base64, 0)}}}
	};
}

FuzeHttp::Response changePassword(State* state, FuzeHttp::Request req) {
	boost::json::string username_j, new_password_hash_base64, intermediate_salt_base64, old_password_hash_base64;
	std::optional<std::string> invite_key;
	std::optional<int> invite_granted_group_id;
	std::cout << "changePassword called" << std::endl;
	try {
		username_j = req.json().at("username").as_string();
		intermediate_salt_base64 = req.json().at("intermediate_salt_base64").as_string();
		new_password_hash_base64 = req.json().at("new_password_hash_base64").as_string();
		old_password_hash_base64 = req.json().at("old_password_hash_base64").as_string();
	}
	catch(const std::exception& e) {
		std::cerr << "JSON error" << std::endl;
		return FuzeHttp::Response{.status = http::status::bad_request, .error_message = std::format("[registerAccount] {}", e.what())};
	}
	std::string username = std::string(username_j);
	if (username.length() > Account::MAX_USERNAME)
		return FuzeHttp::Response{.status = http::status::bad_request, .error_message = std::format("Username length {} is over the limit of {}", username.length(),  Account::MAX_USERNAME)};
	else if (new_password_hash_base64.size() > 500)
		return FuzeHttp::Response{.status = http::status::bad_request, .error_message = std::format("new_password_hash_base64 length {} is over the limit of 500", new_password_hash_base64.size())};
	else if (username.empty())
		return FuzeHttp::Response{.status = http::status::bad_request, .error_message = std::string("Username cannot be empty")};

	char new_password_hash_hash_base64[sodium_base64_ENCODED_LEN(crypto_generichash_BYTES, sodium_base64_VARIANT_URLSAFE)];
	FuzeHttp::generatePasswordHashHashBase64(
		new_password_hash_hash_base64, sizeof new_password_hash_hash_base64,
		new_password_hash_base64.c_str(), new_password_hash_base64.size()
	);
	char old_password_hash_hash_base64[sodium_base64_ENCODED_LEN(crypto_generichash_BYTES, sodium_base64_VARIANT_URLSAFE)];
	FuzeHttp::generatePasswordHashHashBase64(
		old_password_hash_hash_base64, sizeof old_password_hash_hash_base64,
		old_password_hash_base64.c_str(), old_password_hash_base64.size()
	);

	std::optional<int> account_id = state->getIdFromUsername(username);
	if (account_id && state->accountMatchesPassword(account_id.value(), old_password_hash_hash_base64)) {
		state->changeAccountPassword(account_id.value(), new_password_hash_hash_base64, intermediate_salt_base64.c_str());
		return FuzeHttp::Response{
			.status = http::status::ok
		};
	}
	else {
		return FuzeHttp::Response{
			.status = http::status::unauthorized,
			.error_message = std::string("Password is incorrect or the user doesn't exist.")
		};
	}
}
FuzeHttp::Response acceptInvite(State* state, FuzeHttp::Request req, std::string invite_key_base64) {
	std::cout << "Checking invite link '" << invite_key_base64 << "'" << std::endl;
	// std::cout << "client ID is " << client.id << std::endl;
	int granted_group = state->getGrantedGroupIdFromInvite(invite_key_base64);
	if (granted_group == static_cast<int>(BUILTIN_GROUPS::PUBLIC)) {
		return FuzeHttp::Response{
			.status = http::status::bad_request,
			.body = "This invite link is invalid. It may have expired, or it might never had existed to begin with."
		};
	}
	return FuzeHttp::Response{
		.status = http::status::temporary_redirect,
		.headers = {{
			{"Location", std::format("/registration.html?invite={}", invite_key_base64)}
		}}
	};
}

} // namespace Mediaboard
