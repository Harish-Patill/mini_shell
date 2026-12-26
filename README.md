# Mini Shell

A small Unix-style shell written in C. It runs external programs, supports pipes, handles basic built-in commands, and implements job control.

## Build & Run

```bash
make
```

```bash
./a.out
```

The screen is cleared on startup, and the prompt appears as `mini_shell$:`

## Usage

### Command types

**Built-in commands** are handled inside the shell itself:

```bash
fg  
bg
pwd
jobs
exit
cd /tmp
echo hello world
```

**External commands** are programs the shell runs with `fork` and `execvp`:

```bash
ls -l
cat file.txt
ls | grep .c
echo hello | wc
```

**Invalid commands** are not in the shell's built-in or external command list, so the shell prints an error:

```bash
foo
hello_world
xyz -a
```

Each of these prints `Command not found.`

## Author

[Harish Patil](https://github.com/Harish-Patill/)