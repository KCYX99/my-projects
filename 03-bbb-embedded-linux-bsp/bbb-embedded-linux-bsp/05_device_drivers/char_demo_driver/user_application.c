/*
 * Compile for BeagleBone Black (static link for BusyBox rootfs):
 *   arm-linux-gnueabi-gcc user_application.c -o user_application -static
 */
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

#define Reverse_String 1
#define DEVICE_PATH "/dev/demo"
#define BUF_SIZE 50

int main(void)
{
    int fp;
    int choice;
    char input[16];
    char buf[BUF_SIZE];
    ssize_t ret;

    fp = open(DEVICE_PATH, O_RDWR);
    if (fp < 0) {
        perror("Failed to open " DEVICE_PATH);
        return EXIT_FAILURE;
    }

    while (1) {
        printf("\n<1>write <2>read <3>ioctl <4>exit\n> ");
        if (!fgets(input, sizeof(input), stdin))
            break;

        if (sscanf(input, "%d", &choice) != 1) {
            printf("Invalid selection.\n");
            continue;
        }

        switch (choice) {
        case 1:
            printf("Input string: ");
            if (!fgets(buf, sizeof(buf), stdin)) {
                printf("Failed to read input.\n");
                break;
            }
            ret = write(fp, buf, strlen(buf));
            if (ret < 0)
                perror("write failed");
            else
                printf("Wrote %zd bytes.\n", ret);
            break;

        case 2:
            memset(buf, 0, sizeof(buf));
            ret = read(fp, buf, sizeof(buf) - 1);
            if (ret < 0) {
                perror("read failed");
            } else {
                buf[ret] = '\0';
                printf("Read (%zd bytes): %s", ret, buf);
                if (ret == 0 || buf[ret - 1] != '\n')
                    putchar('\n');
            }
            break;

        case 3:
            if (ioctl(fp, Reverse_String, NULL) < 0)
                perror("ioctl failed");
            else
                printf("String reversed.\n");
            break;

        case 4:
            close(fp);
            printf("Device closed. Exiting.\n");
            return EXIT_SUCCESS;

        default:
            printf("Invalid selection.\n");
            break;
        }
    }

    close(fp);
    return EXIT_SUCCESS;
}
