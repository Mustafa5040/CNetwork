#include <arpa/inet.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <unistd.h>

#define SERVER_IP "0.0.0.0"
#define SERVER_PORT 1250
#define BUFFER_SIZE 1024
#define MAX_MSG_LEN 1024
int main()
{
    int status, valread, client_fd, num_send;
    struct sockaddr_in server_addr;
    int opt = 1;
    char *message_to_send = malloc(sizeof(char) * MAX_MSG_LEN);
    char buffer[BUFFER_SIZE] = {0};

    if ((client_fd = socket(AF_INET, SOCK_STREAM, 0)) < 0)
    {
        printf("Failed to create client socket!\n");
        return 1;
    }
    printf("Successfuly created the client socket!\n");

    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(SERVER_PORT);

    if (inet_pton(AF_INET, SERVER_IP, &server_addr.sin_addr) < 0)
    {
        printf("Failed to set server address!\n");
        return -1;
    }
    printf("Successfuly set the server address!\n");

    if ((status = connect(client_fd, (struct sockaddr *)&server_addr, sizeof(server_addr))) < 0)
    {
        printf("Failed to connect to the server!\n");
        return -1;
    }
    printf("Please enter the message you will sent to the server: ");

    if (fgets(message_to_send, MAX_MSG_LEN - 2, stdin) == NULL)
    {
        printf("Failed to get the message from the user!");
        close(client_fd);
        return 1;
    }

    size_t len = strcspn(message_to_send, "\n");
    message_to_send[len] = '\r';
    message_to_send[len + 1] = '\n';
    message_to_send[len + 2] = '\0';

    if ((num_send = send(client_fd, message_to_send, strlen(message_to_send), 0)) <= 0)
    {
        printf("Failed to send the message to the server!\n");
        return -1;
    }
    printf("Hello Message sent to the server!\n");

    valread = read(client_fd, buffer, BUFFER_SIZE - 1);
    printf("Message sent from the server: %s\n", buffer);

    close(client_fd);
    return 0;
}