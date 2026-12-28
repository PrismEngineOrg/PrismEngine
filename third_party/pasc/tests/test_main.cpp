#include <iostream>

void RunLexerParserTests();
void RunPacVmTests();

int main() {
    RunLexerParserTests();
    RunPacVmTests();
    std::cout << "All PrismAnim (.pas/.pac) tests passed!\n";
    return 0;
}
