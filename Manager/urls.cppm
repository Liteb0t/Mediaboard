// Copyright (c) 2026, Fuze.page
// Fuze Human-oriented License v1
module;
#include "beast.hpp"
export module Mediaboard.Manager.URLs;
import :registration;

import FuzeHttp.Controller;
import Mediaboard.Manager.Resolvers;
import Mediaboard.Manager.State;
import Mediaboard.Manager.Views;

using namespace FuzeHttp;
using namespace boost::beast::http;

export namespace Mediaboard {
namespace Manager {
void addURLsToController(FuzeHttp::Controller<State*>* controller) {

	addRegistrationURLsToController(controller);
	controller->addPatterns()
	(verb::get, showDocument,						"*")
	(verb::post, createServer,		"create", std::string{})
	(verb::post, updateServers,		"update")
	(verb::get, listServers,		"list")
	(verb::post, startServer,		"server", std::string{}, "start")
	;
}
}
} // export namespace Mediaboard
