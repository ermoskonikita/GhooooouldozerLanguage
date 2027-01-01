#include "Assembler.h"
#include "Virtual_Machine.h"
#include "Lexer.h"
#include "Parser.h"
#include <iostream>
#include <fstream>
#include <filesystem>
#include <sstream>
#include <stdexcept>
#include <string>
#include <chrono>

#ifdef _WIN32
#include <conio.h>
#endif

int main(int argc, char* argv[]) {

	std::filesystem::path script_path = "code.txt";
	int exit_code = 0;

	do {
		if (argc == 2) {
			script_path = argv[1];
		}
		else if (argc > 2) {
			std::cerr << "ERROR: Usage: VirtualMachine.exe [path_to_script]\n";
			exit_code = 1;
			break;
		}

		std::ifstream file(script_path);
		try {
			if (!file.is_open()) throw std::runtime_error("Failed to open file!");
			std::ostringstream buf;
			buf << file.rdbuf();
			file.close();

			//using clock = std::chrono::steady_clock;

			//auto t0 = clock::now();

			Lexer lexer(std::move(buf).str());
			Parser parser(lexer.tokenize());
			parser.parse();

			Assembler assembler(parser.getBytecode());

			Virtual_Machine vm(assembler.Compile(),parser.getFieldNames(),parser.getTypes());
			vm.run();
			//auto t1 = clock::now();
			//double run_ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
			//std::cout << "\nRun: " << run_ms << " ms\n";
		}
		catch (const std::exception& ex) {
			std::cerr << ex.what() << '\n';
			exit_code = 1;
			break;
		}
	} while (false);

#ifdef _WIN32
	std::cout << "\nPress any key to exit...";
	(void)_getch();
#else
	std::cout << "\nPress Enter to exit...";
	std::cin.clear();
	(void)std::cin.get();
#endif

	return exit_code;
}