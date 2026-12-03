#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#include <signal.h>
#include <pthread.h>
#include <errno.h>
#include <math.h>

#define PORT 1250
#define BUFFER_SIZE 2048
#define MAX_THREAD_NUM 1024
#define MAX_MESSAGE_SIZE 1024 // 20 mb
#define MAX_HEADER_SIZE 1024  // 50kb
#define MAX_RETRY 3
struct client_session
{
    int client_fd;
    int server_fd;
    pthread_t *threads;
    pthread_mutex_t *lock;
    int *free_head;
    int *free_threads;
    int thread_index;
};

void *handle_client(void *arg);
void fl_init(pthread_t *threads, int *free_threads, int *free_head);
int fl_assign_seat(pthread_mutex_t *lock, int *free_threads, int *free_head);
void fl_free_seat(int index, pthread_mutex_t *lock, int *free_threads, int *free_head);
pthread_t initialize_thread(void *target_function, struct client_session *cl_session);
int send_a_message(char *message_to_send, int client_fd);

int main()
{
    pthread_mutex_t lock;
    pthread_mutex_init(&lock, NULL);

    pthread_t threads[MAX_THREAD_NUM];
    int free_threads[MAX_THREAD_NUM];
    int free_head;
    int server_fd;
    int opt = 1;
    struct sockaddr_in server_addr;

    socklen_t addrlen = sizeof(server_addr);

    if ((server_fd = socket(AF_INET, SOCK_STREAM, 0)) < 0)
    {
        printf("Failed to create socket!\n");
        return 1;
    }
    printf("Socket created successfully!\n");

    if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR | SO_REUSEPORT, &opt, sizeof(opt)) < 0)
    {
        printf("Failed to set thesocket type!\n");
        return 1;
    }
    printf("Successfully set the socket type!\n");

    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(PORT);

    if (bind(server_fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0)
    {
        printf("Failed to bind the socket!\n");
        return 1;
    }
    printf("Server binded successfully!\n");

    if (listen(server_fd, SOMAXCONN) < 0)
    {
        printf("Failed to set listen socket!\n");
        return 1;
    }
    printf("Successfuly make socket listen!\n");

    fl_init(threads, free_threads, &free_head);

    printf("Press ESC to close the server!\n");

    while (1)
    {

        int client_fd;
        struct sockaddr_in client_addr;
        addrlen = sizeof(client_addr);
        if (((client_fd = accept(server_fd, (struct sockaddr *)&client_addr, &addrlen)) < 0))
        {
            printf("Failed to accept new connection!\n");
            continue;
        }

        pthread_t thread;

        struct client_session *cl_session = malloc(sizeof(struct client_session));
        if (cl_session == NULL)
        {
            printf("Failed to malloc!\n");
            continue;
        }
        cl_session->client_fd = client_fd;
        cl_session->server_fd = server_fd;
        cl_session->threads = threads;
        cl_session->lock = &lock;
        cl_session->free_head = &free_head;
        cl_session->free_threads = free_threads;

        printf("PRE client: %d\n", client_fd);
        if ((thread = initialize_thread(handle_client, cl_session)) == 0)
        {
            printf("Failed to handle a new connection! client_fd: %d", client_fd);
            close(client_fd);
            continue;
        }
        printf("Successfuly accepted new connection!\n");
    }
}

pthread_t initialize_thread(void *target_function, struct client_session *cl_session)
{
    int fl_status;
    pthread_t thread;
    int t_status;

    pthread_t *threads = cl_session->threads;
    pthread_mutex_t *lock = cl_session->lock;
    int *free_head = cl_session->free_head;
    int *free_threads = cl_session->free_threads;

    if ((fl_status = fl_assign_seat(lock, free_threads, free_head)) < 0)
    {
        printf("Failed to assign empty seat, there is no empty seat!");
        free(cl_session);
        return 0;
    }
    cl_session->thread_index = fl_status;
    if ((t_status = pthread_create(&thread, NULL, target_function, cl_session)) != 0)
    {
        printf("Failed to create thread!");
        fl_free_seat(fl_status, lock, free_threads, free_head);
        free(cl_session);
        return 0;
    }
    pthread_mutex_lock(lock);
    threads[fl_status] = thread;
    pthread_mutex_unlock(lock);

    return thread;
}

void *handle_client(void *arg)
{
    printf("hi");
    if (arg == NULL)
        return NULL;

    struct client_session *session = (struct client_session *)arg;

    int client_fd = session->client_fd;
    int server_fd = session->server_fd;
    pthread_mutex_t *lock = session->lock;
    int *free_head = session->free_head;
    int *free_threads = session->free_threads;
    int thread_index = session->thread_index;

    char *http_seperator = "\r\n";
    int seperator_length = strlen(http_seperator);
    pthread_t thread_info = pthread_self();

    pthread_detach(pthread_self());

    char buffer[BUFFER_SIZE] = {0};

    char message_to_send[MAX_MESSAGE_SIZE] = {0};
    int len = snprintf(NULL, 0, "Greeting, earthlings!\n[DEBUG] server_fd: %d client_fd: %d thread_id: %lu\n", server_fd, client_fd, thread_info);
    if (len < 0 || len >= MAX_MESSAGE_SIZE)
    {
        goto handle_cleanup;
    }
    snprintf(message_to_send, len + 1, "Greeting, earthlings!\n[DEBUG] server_fd: %d client_fd: %d thread_id: %lu\n", server_fd, client_fd, thread_info);

    ssize_t total_read;
    printf("its okay until now");
    while (1)
    {
        printf("loop\n");
        ssize_t current_read = 0;
        if ((current_read = read(client_fd, buffer + total_read, BUFFER_SIZE - total_read - 1)) <= 0)
        {
            if (current_read == 0 || (current_read == -1 && (errno != EINTR) && (errno != EAGAIN)))
            {
                printf("Error reading the message from the client: %d! thread_id: %lu num_read: %zd\n", client_fd, thread_info, current_read);
                goto handle_cleanup;
            }
            continue;
        }

        // current_read gauranteed to be greater than 0
        printf("[MSG] From Client: %s\n", buffer);

        total_read += current_read;
        buffer[total_read] = '\0';
        char *ptr = buffer;
        
        int seperator_count = 0;
        while ((ptr = strstr(ptr, http_seperator)) != NULL)
        {
            printf("heyy\n");
            ++seperator_count;
            ptr += seperator_length;
        }

        if (seperator_count <= 0)
        {
            if (total_read >= MAX_HEADER_SIZE)
            {
                int sent_num;
                if ((sent_num = send_a_message("HTTP/1.1 431 Request Header Fields Too Large\n", client_fd)) < 0)
                {
                    printf("Failed to return 431!\n");
                    goto handle_cleanup;
                }
                printf("Successfuly returned 431 bad request!\n");
                goto handle_cleanup;
            }
            printf("seperator not found in this tick of the loop!\n");
            continue;
        }

        printf("parse http request.");
        send_a_message(message_to_send, client_fd);
        // parse http request
    }

    /*
     int num_of_tries = 0;
     ssize_t sent_bytes = 0;
     while (num_of_tries < MAX_RETRY && sent_bytes < len + 1)
     {
         ++num_of_tries;
         ssize_t status = send(client_fd, message_to_send+sent_bytes, strlen(message_to_send + sent_bytes)+1, 0);
         if (status < 0)
             continue;
         sent_bytes += status;
     }

     if (sent_bytes < len + 1)
     {
         printf("Failed to send the message to the client!");
     }
     else
     {
         printf("Message\"%s\" sent to the client: %d\n", message_to_send, client_fd);
     }
     */
    goto handle_cleanup;

handle_cleanup:
    fl_free_seat(thread_index, lock, free_threads, free_head);
    free(session);
    close(client_fd);
    pthread_exit(0);
}

int send_a_message(char *message_to_send, int client_fd)
{
    if (message_to_send == NULL)
    {
        return -1;
    }
    int len = strlen(message_to_send);
    int num_of_tries = 0;
    ssize_t sent_bytes = 0;
    while (num_of_tries < MAX_RETRY && sent_bytes < len + 1)
    {
        ++num_of_tries;
        ssize_t status = send(client_fd, message_to_send + sent_bytes, strlen(message_to_send + sent_bytes) + 1, 0);
        if (status < 0)
            continue;
        sent_bytes += status;
    }

    if (sent_bytes < len + 1)
    {
        printf("Failed to send the message to the client!");
        return -1;
    }

    printf("Message\"%s\" sent to the client: %d\n", message_to_send, client_fd);
    return sent_bytes;
}

void parser()
{
}
void fl_init(pthread_t *threads, int *free_threads, int *free_head)
{
    memset(threads, 0, sizeof(pthread_t) * MAX_THREAD_NUM);
    for (int i = 0; i < MAX_THREAD_NUM - 1; ++i)
    {
        free_threads[i] = i + 1;
    }
    free_threads[MAX_THREAD_NUM - 1] = -1;
    *free_head = 0;
}

void fl_free_seat(int index, pthread_mutex_t *lock, int *free_threads, int *free_head)
{
    pthread_mutex_lock(lock);
    if (index < 0 || index >= MAX_THREAD_NUM)
    {
        pthread_mutex_unlock(lock);
        return;
    }
    if (free_threads[index] != -2)
    {
        pthread_mutex_unlock(lock);
        return;
    }

    free_threads[index] = *free_head;
    *free_head = index;
    pthread_mutex_unlock(lock);
}

int fl_assign_seat(pthread_mutex_t *lock, int *free_threads, int *free_head)
{
    pthread_mutex_lock(lock);
    if (*free_head == -1)
    {
        pthread_mutex_unlock(lock);
        return -1;
    }

    int next_head = free_threads[*free_head];
    int assigned_index = *free_head;
    *free_head = next_head;
    free_threads[assigned_index] = -2;
    pthread_mutex_unlock(lock);

    return assigned_index;
}

int max(int a, int b)
{
    return (a > b) ? a : b;
}

int min(int a, int b)
{
    return (a < b) ? a : b;
}