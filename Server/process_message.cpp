// Copyright (c) 2026, Fuze.page
// Fuze Human-oriented License v1
module;
#include <boost/json.hpp>
#include <chrono>
#include <format>
#include <print>
#include <regex>
#include <string>
module Mediaboard.State;
import Mediaboard.File;
import Mediaboard.Message;
import FuzeHttp.Utils;

namespace Mediaboard {

struct MessageRegexContext {
	const State* state;
	const Board* board;
	const Thread* thread;
	const Message* message;
	std::smatch match;
};
MessageRegexContext getMessageContext(const State* state, const Board* board, const Thread* thread, Message* message) {
	MessageRegexContext context(
		state,
		board,
		thread,
		message
	);
	return context;
}
struct Regex {
	Regex(std::string pattern) : regex(pattern, std::regex::optimize), raw_string(pattern) {
	}
	std::regex regex;
	const std::string raw_string;
};
struct RegexProcessorSlot {
	Regex regex;
	std::function<std::optional<std::string>(const MessageRegexContext&)> process;
};
static std::string createAnchorElementFromURL(const std::string& url) {
	return std::format(R"-(<a href="{}" target="_blank" rel="noopener nofollow">{}</a>)-", url, url);
}
static std::string createAnchorElement(const std::string& href, const std::string& display) {
	return std::format(R"-(<a href="{}" target="_blank" rel="noopener nofollow">{}</a>)-", href, display);
}
// FYI, the default std::regex dialect is ECMAscript
inline static const std::vector<RegexProcessorSlot> regex_rules = {
	{Regex(R"-(\w+:\/\/(?:(?:www\.|old\.)?vocaroo\.com|voca\.ro)\/((?:i\/)?\w+))-"), [](const MessageRegexContext& context)->std::optional<std::string>{
		const std::string id = context.match[1];
		if (!std::all_of(id.begin(), id.end(), [](char c){ return std::isalnum((unsigned char)c); }))
			return {};
		else {
			return std::format(R"-({}<br><media-embed data-iframe-src="https://vocaroo.com/embed/{}?autoplay=0" class="EmbedFigure"><figcaption class="EmbedIframe">Embed Vocaroo</figcaption><iframe style="display: none" width="300" height="60" frameborder="0" src=""></iframe></media-embed>)-", createAnchorElementFromURL(context.match.str()), id);
		}
	}},
	{Regex(R"-(\w+:\/\/(?:youtu.be\/|[\w.]*youtube[\w.]*\/.*(?:v=|\bembed\/|\bv\/|live\/|shorts\/))([\w\-]{11})([\w&=?]*)\b)-"), [](const MessageRegexContext& context)->std::optional<std::string>{
		const std::string id = context.match[1];
		if (!std::all_of(id.begin(), id.end(), [](char c){ return std::isalnum((unsigned char)c) || c == '_' || c == '-'; }))
			return {};
		const std::string parameters = context.match[2];
		std::smatch start_match;
		if (std::regex_search(parameters, start_match, std::regex(R"-("\b(?:star)?t\=(\d+))-"))) {
			std::println("start_match: {}", start_match.str()); // from which to get video start time
		}
		return std::format(R"-({}<br><media-embed data-iframe-src="//www.youtube.com/embed/{}?rel=0&wmode=opaque{}" class="EmbedFigure"><figcaption class="EmbedIframe">Embed YouTube video</figcaption><iframe style="display: none" allowfullscreen="true" width="360" height="240" src=""></iframe></media-embed>)-", createAnchorElementFromURL(context.match.str()), id, start_match.empty() ? "" : std::format("&start={}", start_match.str()));
	}},
	{Regex(R"-(#(\w*)\/(\d*)\/(\d*)\b)-"), [](const MessageRegexContext& context)->std::optional<std::string>{
		const std::string board_slug = context.match[1];
		const std::string thread_id_str = context.match[2];	std::optional<int> thread_id;
		const std::string reply_id_str = context.match[3];	std::optional<int> reply_id;
		std::println("Reply string found: \nBoard: {}\nThread: {}\nReply: {}", board_slug, thread_id_str, reply_id_str);
		// validation
		if (!board_slug.empty() && !FuzeHttp::isValidURLParameter(board_slug))
			return {};
		if (!thread_id_str.empty()) {
			int thread_id_parse_result;
			std::from_chars_result thread_id_int_parse_res = std::from_chars(thread_id_str.data(), thread_id_str.data() + thread_id_str.size(), thread_id_parse_result);
			if (thread_id_int_parse_res.ec == std::errc()) // no error
				thread_id = thread_id_parse_result;
		}
		if (!reply_id_str.empty()) {
			int reply_id_parse_result;
			std::from_chars_result reply_id_int_parse_res = std::from_chars(reply_id_str.data(), reply_id_str.data() + reply_id_str.size(), reply_id_parse_result);
			if (reply_id_int_parse_res.ec == std::errc()) // no error
				reply_id = reply_id_parse_result;
		}
		// else
		// 	reply_id = 0;
		if (board_slug.empty() && !thread_id && !reply_id)
			return {}; // All three parameters are empty
		else if (!board_slug.empty() && !thread_id && reply_id)
			return {}; // Cannot reference reply if board is specified but not a thread
		// else if (context.message->isOP() && !reply_id)
		// 	return {}; // cannot auto-reference OP inside the OP
		else {
			std::string normalised_board_slug = board_slug.empty() ? context.board->getSlug() : board_slug;
			std::string normalised_thread_id = !thread_id ? std::to_string(context.thread->getId()) : std::to_string(thread_id.value());
			std::string normalised_reply_id = !reply_id ? "0" : std::to_string(reply_id.value());
			return std::format(R"-(<a href="#/board/{}/thread/{}/reply/{}">#{}/{}/{}</a>)-", normalised_board_slug, normalised_thread_id, normalised_reply_id, board_slug, thread_id_str, reply_id_str);
		}
	}},
	// URL regex
	{Regex(R"-(https?://([^\s<>"']*[^\s<>"'.,;:!?)\]}]))-"), [](const MessageRegexContext& context)->std::optional<std::string>{
		const std::string url = context.match.str();
		const std::string url_sans_protocol = context.match[1];
		std::println("Found URL: {}", url);
		std::println("Cleaned:   {}", url_sans_protocol);
		return createAnchorElement(url, url_sans_protocol);
	}},
	{Regex(R"-(\b(nigger)\b)-"), [](const MessageRegexContext& context)->std::optional<std::string>{
		return "N word";
	}}
};
// https://stackoverflow.com/a/5665377/18658154
static std::string escapeHTML(const std::string& data) {
	std::string buffer;
	buffer.reserve(data.size());
	for(size_t pos = 0; pos != data.size(); ++pos) {
		switch(data[pos]) {
			case '&':  buffer += "&amp;";       break;
			case '\"': buffer += "&quot;";      break;
			case '\'': buffer += "&apos;";      break;
			case '<':  buffer += "&lt;";        break;
			case '>':  buffer += "&gt;";        break;
			default:   buffer += data[pos];  break;
		}
	}
	std::println("[escapeHTML] returning {}", buffer);
	return buffer;
}
std::optional<std::string> createEmbedIfMatchExistsForURL(MessageRegexContext context, const std::string& url) {
	for (auto& rule : regex_rules) {
		if (std::regex_search(url, context.match, rule.regex.regex))
			return rule.process(context);
	}
	return {};
}
const std::string getConsolidatedRegexString(const std::vector<RegexProcessorSlot>& regex_rules) {
	std::string consolidated_regex_string = "";
	for (const RegexProcessorSlot& regex_slot : regex_rules) {
		consolidated_regex_string += regex_slot.regex.raw_string + "|";
	}
	consolidated_regex_string = consolidated_regex_string.substr(0, consolidated_regex_string.length() - 1); // remove last |
	std::println("consolidated_regex_string: {}", consolidated_regex_string);
	return consolidated_regex_string;
}
std::optional<std::string> createProcessedMessageContent(MessageRegexContext&& context, const std::string& raw_content) {
	std::string result;
	size_t number_of_matches = 0;
	std::string content = escapeHTML(raw_content);
	std::regex consolidated_regex(getConsolidatedRegexString(regex_rules));
	auto matches_begin = std::sregex_iterator(content.begin(), content.end(), consolidated_regex);
	auto matches_end = std::sregex_iterator();
	// std::regex url_regex(R"(https?://[^\s<]+)");
	// auto urls_begin = std::sregex_iterator(content.begin(), content.end(), url_regex);
	// auto urls_end = std::sregex_iterator();
	std::size_t last_match_index = 0;
	if (std::distance(matches_begin, matches_end) == 0)
		return {};
	for (std::sregex_iterator i = matches_begin; i != matches_end; ++i, ++number_of_matches) {
		std::smatch match = *i;
		result += content.substr(last_match_index, match.position() - last_match_index);
		if (std::optional<std::string> embed = createEmbedIfMatchExistsForURL(context, match.str()))
			result += embed.value();
		else
			result += match.str();
		last_match_index = match.position() + match.length();
	}
	result += content.substr(last_match_index);
	// std::println("Found {} URLs", number_of_matches);
	return result;
}
// } // namespace Mediaboard
//
// export namespace Mediaboard {
struct CachedJson {
	CachedJson(MessageRegexContext&& context) {
		const Message* message = context.message;
		int time_since_epoch = std::chrono::duration_cast<std::chrono::seconds>(message->createdAt().time_since_epoch()).count();
		std::optional<std::string> processed_message_content = createProcessedMessageContent(std::move(context), message->getContent());
		data = {
			{"type", "post"},
			{"id", message->getId()},
			{"thread_id", message->getThreadId()},
			{"id_in_thread", message->getIdInThread()},
			{"name", message->getAuthorUsername()},
			{"created_at", time_since_epoch},
			{"content", processed_message_content ? processed_message_content.value() : message->getContent()},
			{"contains_html", processed_message_content ? true : false}
		};
		if (message->getHighestRankedGroupName()) // this is like ## JANNY after the name
			data.emplace("highest_ranked_group_name", message->getHighestRankedGroupName().value());
		boost::json::array files_json;
		for (File* file : message->files) {
			files_json.emplace_back(file->asJson());
		}
		data.emplace("files", files_json);
	}
	boost::json::object data;
};

void State::cacheMessageIfUncached(const Board* board, const Thread* thread, Message* message) {
		if (!message->cached_json) {
			CachedJson cached_json(getMessageContext(this, board, thread, message));
			message->cached_json = cached_json.data;
		}
	}
} // export namespace
