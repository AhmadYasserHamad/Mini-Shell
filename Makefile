all: myshell
	@chmod +x myshell

myshell: command.o tokenizer.o
	@g++ -std=c++17 command.o tokenizer.o -o myshell

command.o: command.cc command.h
	@g++ -std=c++17 command.cc -c -o command.o

tokenizer.o: tokenizer.cc tokenizer.h
	@g++ -std=c++17 tokenizer.cc -c -o tokenizer.o

clean:
	@rm command.o tokenizer.o myshell