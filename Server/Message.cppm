// Copyright (c) 2026, Fuze.page
// Fuze Human-oriented License v1
module;
#include <ctime>
#include <boost/json.hpp>
#include <expected>
#include <iostream>
#include <print>
#include <string>
export module Mediaboard.Message;

import FuzeDBI;
import FuzeHttp.Core;
import Mediaboard.File;

export namespace Mediaboard {
class Message {
public:
	// Cache message from database
	Message(int id, int thread_id, int id_in_thread, std::chrono::time_point<std::chrono::system_clock> created_at, int author_client_id,  std::string author_username, std::optional<std::string> highest_ranked_group_name, std::string content, bool deleted = false)
			: id(id),
			thread_id(thread_id),
			id_in_thread(id_in_thread),
			created_at(created_at),
			author_client_id(author_client_id),
			author_username(author_username),
			highest_ranked_group_name(highest_ranked_group_name),
			content(content),
			// files(files),
			deleted(deleted) {
		// cacheInternalJSON();
	}

	inline static const size_t MAX_NAME = 32;
	inline static const size_t MAX_CONTENT = 5000;
	inline static const size_t MAX_NUMBER_OF_FILES = 4;
	// Save message when JSON is received
	struct Validated {
		int thread_id;
		std::optional<std::string> highest_ranked_group_name;
		// int id_in_thread;
		std::string name;
		std::string content;
		std::vector<File*> files;
	};
	Message(FuzeDBI::Connection* db, Validated input, int author_client_id, int thread_id, int id_in_thread, int board_id)
			: id(db->incrementSequence("message_id")),
			author_client_id(author_client_id),
			author_username(input.name.length() == 0 ? "Anonymous" : input.name),
			highest_ranked_group_name(input.highest_ranked_group_name),
			content(input.content),
			thread_id(thread_id),
			id_in_thread(id_in_thread),
			files(input.files),
			created_at(std::chrono::system_clock::now()),
			deleted(false) {
		// cacheInternalJSON();
		int time_since_epoch = std::chrono::duration_cast<std::chrono::seconds>(this->created_at.time_since_epoch()).count();
		// save shit to database
		db->query<void>("INSERT INTO message(id, thread_id, id_in_thread, author_client_id, author_username, created_at, content) VALUES ($1, $2, $3, $4, $5, $6, $7)", this->id, this->thread_id, this->id_in_thread, author_client_id, this->author_username, time_since_epoch, this->content);
		if (highest_ranked_group_name) {// this is like ## JANNY after the name
			db->query<void>("UPDATE message SET highest_ranked_group_name = $1 WHERE id = $2",  highest_ranked_group_name.value(), id);
		}
		this->files_i = 0;
		for (File* file : input.files) {
			file->coupleToPost(board_id, this->id);
		}
	}
	boost::json::object asJson(const std::optional<FuzeHttp::Client>& client) const {
		if (!cached_json)
			throw std::runtime_error("[Message] asJson() called without first caching");
		boost::json::object message_as_json = cached_json.value();
		message_as_json["is_author"] = client && client.value().id == author_client_id;
		return message_as_json;
	}
	std::optional<boost::json::object> cached_json;
	void addFile(File* file) { this->files.push_back(file); }
	// std::string getKey() const { return this->key; }
	std::chrono::time_point<std::chrono::system_clock> createdAt() const { return this->created_at; }
	void markAsDeleted() {
		this->deleted = true;
		for (auto& file : this->files)
			file->markAsDeleted();
		// uncacheInternalJSON();
	}
	int getId() const { return this->id; };
	int getThreadId() const { return this->thread_id; };
	int getIdInThread() const { return this->id_in_thread; };
	bool isOP() const { return this->id_in_thread == 0; }
	bool isDeleted() const { return this->deleted; }
	bool clientIsAuthor(const FuzeHttp::Client& client) const { return client.id == this->author_client_id; }
	std::string getAuthorUsername() const { return this->author_username; }
	std::optional<std::string> getHighestRankedGroupName() const { return this->highest_ranked_group_name; }
	std::string getContent() const { return this->content; }
	std::vector<File*> files;
private:
	/*
	boost::json::object createJSON() const {
		boost::json::object message_as_json;
		int time_since_epoch = std::chrono::duration_cast<std::chrono::seconds>(this->created_at.time_since_epoch()).count();
		std::optional<std::string> processed_message_content = createProcessedMessageContent(content);
		message_as_json = {
			{"type", "post"},
			{"id", id},
			{"thread_id", thread_id},
			{"id_in_thread", id_in_thread},
			{"name", author_username},
			{"created_at", time_since_epoch},
			{"content", processed_message_content ? processed_message_content.value() : content},
			{"contains_html", processed_message_content ? true : false}
		};
		if (highest_ranked_group_name) // this is like ## JANNY after the name
			message_as_json.emplace("highest_ranked_group_name", highest_ranked_group_name.value());
		return message_as_json;
	}
	*/
	// void cacheInternalJSON() {
	// 	this->post_as_json = createJSON();
	// }
	// void uncacheInternalJSON() {
	// 	this->post_as_json = {};
	// }
	// inline static const std::vector<RegexProcessorSlot> general_embed_rules = {
	// 	{std::regex(R"-(#\d*\/(\d+)\b)-"}, //TODO add reply link creation
	// };
	int id;
	int thread_id;
	int id_in_thread;
	// char upload_timestamp[20];
	short files_i;
	int author_client_id;
	std::string author_username;
	std::optional<std::string> highest_ranked_group_name;
	std::string content;
	std::optional<boost::json::object> post_as_json;
	std::chrono::time_point<std::chrono::system_clock> created_at;
	// std::string key;
	bool deleted;
}; // class Message

} // namespace Mediaboard
