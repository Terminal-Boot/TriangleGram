
#ifdef _DEBUG

#pragma once

#include <iostream>

template <typename T>
class PrintDead : public T {
public:
	template <typename... Args>
	PrintDead(Args&&... args) : T(std::forward<Args>(args)...) {}

	~PrintDead() {
		std::cout
			<< "\033[32m"
			<< "Instance of class "
			<< typeid(T).name()
			<< " is dead!"
			<< "\033[0m"
			<< std::endl;
	}
};


#endif
