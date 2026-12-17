#include <iostream>
#include <cstdio>
#include <fcntl.h>
#include <unistd.h>

#include "io_utils.hpp"

int main(int argc, char* argv[])
{
    if (argc != 2)
    {
        std::cerr << "Usage: file_seek <file>\n";
        return 1;
    }

    int fd = open(argv[1], O_RDONLY);

    if (fd == -1)
    {
        std::perror("open");
        return 1;
    }

    off_t size = lseek(fd, 0, SEEK_END);

    if (size == -1)
    {
        std::perror("lseek");
        close(fd);
        return 1;
    }

    std::cout << "File size: " << size << '\n';

    off_t position = lseek(fd, 4, SEEK_SET);

    if (position == -1)
    {
        std::perror("lseek");
        close(fd);
        return 1;
    }

    std::cout << "Current offset: " << position << '\n';

    char buffer[4];

    ssize_t n = read_retry(fd, buffer, sizeof(buffer));

    if (n == -1)
    {
        std::perror("read");
        close(fd);
        return 1;
    }

    std::cout << "Read content: ";
    std::cout.write(buffer, n);
    std::cout << '\n';

    position = lseek(fd, 0, SEEK_CUR);

    if (position == -1)
    {
        std::perror("lseek");
        close(fd);
        return 1;
    }

    std::cout << "Offset after read: " << position << '\n';

    close(fd);

    return 0;
}