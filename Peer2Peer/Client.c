#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <errno.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <netdb.h>
#include <string.h>

int port;

int main(int argc, char *argv[])
{

  //Serverul creeaza un socket pentru client ca sa se poata conecta la server
    int client_fd;
    struct sockaddr_in address;

    char msg[100];
    char buffer[1024];

    //Verificam daca serverul primeste 2 argumente, IP-ul si portul
    if(argc!=3)
    {

        printf ("Sintaxa: %s <adresa_server> <port>\n", argv[0]);
      return -1;
    }

    port = atoi(argv[2]);

    if ((client_fd = socket (AF_INET, SOCK_STREAM, 0)) == -1)
    {
      perror ("Eroare la socket().\n");
      return errno;
    }

    address.sin_family = AF_INET;
    address.sin_addr.s_addr = inet_addr(argv[1]);
    address.sin_port = htons(port);

    if (connect( client_fd, (struct sockaddr *) &address, sizeof(struct sockaddr)) == -1)
    {
        perror ("[client]Eroare la connect().\n");
      return errno;
    }

    printf("Connected to server on %s:%d.\n", argv[1],port);

    //Ne-am conectat la server

    while(1) {
        printf("> ");
        
        fflush(stdout);

        if(fgets(msg,sizeof(msg),stdin) == NULL){
            break;
        }

        msg[strcspn(msg,"\n")] = '\0';

        if(strlen(msg) == 0)
        {
            continue;
        }

        int is_downloaded = 0;

        char filename_to_save[256];

        if(strncmp(msg, "GETFILE", 7) == 0)
        {

          is_downloaded = 1;

          //putem extrage numele fisierului simplist pentru a-l salva local
          //formatul GETFILE FILENAME=nume.extensie

          char *p = strstr(msg, "FILENAME=");

          if(p){

            strcpy(filename_to_save, p+9); //sarim peste FILENAME=

            if(filename_to_save[0]=='"'){
              memmove(filename_to_save,filename_to_save+1,strlen(filename_to_save));
            }

            int len = strlen(filename_to_save);

            if(len>0 && filename_to_save[len-1] == '"'){
              filename_to_save[len-1] = '\0';
            }

          }
          
           else {
            is_downloaded = 0;
            strcpy(filename_to_save, "nothing.txt"); //fallback daca nu merge filename
           }

        }

        send(client_fd,msg,strlen(msg),0);



        memset(buffer,0,sizeof(buffer));
        int bytes = read(client_fd,buffer,sizeof(buffer)-1);

        if (bytes <= 0)
        {
            printf("server closed the connections.\n");
            break;

        }

        if(is_downloaded && strncmp(buffer,"FOUND",5) == 0)
        {

          //parsam marimea fisierului
          long file_size= atol(buffer + 6);
          printf("Downloading file '%s' (%ld bytes)...\n",filename_to_save,file_size);


          //deschidem fisier local pentru scriere
          FILE *fp = fopen(filename_to_save,"wb");
          if(!fp) 
          {
            printf("Error creating local file.\n");
          }
          else
          {

            long total_received = 0;
            char file_buf[1024];


            //descarcarea

            while(total_received < file_size){

              int received = read(client_fd, file_buf, sizeof(file_buf));
              if(received <= 0) break;

              fwrite(file_buf, 1, received, fp);

              total_received += received;
            }

            fclose(fp);

            printf("Download complete!\n");


          }

        }

        else{
          //alte comenzi
                  printf("Server replied: %s\n", buffer);

        }



    }

    close(client_fd);
    printf("Disconnected.\n");
    return 0;


}