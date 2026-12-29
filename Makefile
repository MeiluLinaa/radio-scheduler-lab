CXXFLAGS = -std=c++17 -Wall -Wextra -Wpedantic -Werror -O2
.PHONY: test demo
demo: test
	./scheduler
	python3 report.py
test: scheduler
	./scheduler --test
scheduler: scheduler.cpp
	$(CXX) $(CXXFLAGS) $< -o $@
