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
			std::stringstream buf;
			buf << file.rdbuf();
			file.close();

			Lexer lexer(std::move(buf).str());
			Parser parser(lexer.tokenize());
			parser.parse();

			Assembler assembler(parser.getBytecode());

			Virtual_Machine vm(assembler.Compile());
			vm.run();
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