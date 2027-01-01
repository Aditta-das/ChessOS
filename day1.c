#include <stdio.h>
#include <unistd.h>

int main(void) {
    sleep(2);
    printf("\n\n*** Welcome to Chess OS! ***\n");
    for (;;) pause();
}