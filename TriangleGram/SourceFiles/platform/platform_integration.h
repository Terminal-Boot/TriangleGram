#pragma once

namespace Platform {

class Integration {
public:
	virtual void init() {
	}

	void requestConnectionCheck();
	[[nodiscard]] rpl::producer<> connectionCheckRequests() const;

	virtual ~Integration();

	[[nodiscard]] static std::unique_ptr<Integration> Create();
	[[nodiscard]] static Integration &Instance();

private:
	rpl::event_stream<> _connectionCheckRequests;

};

}
