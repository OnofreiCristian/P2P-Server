#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <dirent.h>
#include <sys/stat.h>
#include <regex.h>
#include <signal.h>


#define PORT 8888

struct ClientRequest{

    //comanda principala
    char command[16];

    //parametrii comenzii
    char regex_pattern[256];
    char file_type[10];
    long min_size;
    long max_size;

    char filename_request[256];
    char username[64];
    char password[64];


};

//functie ca sa verificam daca exista combo de username + password
int validate_login (char *username, char *password){


    FILE *fp = fopen("users.txt","r");

    if(fp == NULL)
    {
        perror("Eroare la deschiderea fisierului cu useri.");
        return 0;
    }

    char line[256];
    char db_user[64];
    char db_password[64];

    int found = 0;

    //citim fisierul linie cu linie

    while(fgets(line,sizeof(line), fp))
    {

        //curatam linia, adaugam indicator de terminare la fnial

        line[strcspn(line,"\n")] = 0;

        //parsam linia: primul cuvant e user, al doilea este password

        if(sscanf(line, "%s %s", db_user, db_password) == 2)
        {
            if(strcmp(username,db_user) == 0 && strcmp(password, db_password) == 0)
            {
                found = 1;
                break;
            }
        }
    }

    fclose(fp);

    return found;

}




int main()
{

    int socket_fd, client_fd;
    struct sockaddr_in address;
    socklen_t address_length = sizeof(address);

    socket_fd = socket(AF_INET,SOCK_STREAM,0); // am creat un socket pentru a putea crea o conexiune cu clientii

    if (socket_fd == -1)
    {

        perror("Error: socket creation.");
        exit(400);

    }


    //acum, o sa setam adresele IP si portul pentru address

    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(PORT);

    //am setat familia adresei, ce ip-uri putem primi (pe toate, in acest caz), si portul folosit


    //vom seta niste setari pentru server ca sa nu tot asteptam cand inchidem serverul, pentru ca portul sa devina valabil

    int optval = 1;

    if (setsockopt(socket_fd,SOL_SOCKET,SO_REUSEADDR,&optval,sizeof(optval)) != 0 )
    {
        perror("Error: setting socket option");
        exit(407);
    }


    //acum, vom 'lega' socket-ul de o adresa ip




    if (bind(socket_fd, (struct sockaddr *)&address, sizeof(address)) <0)
    {

        perror("Error: binding socket");
        exit(401);

    }


    //acum, ascultam pe socket-ul nostru (adica pe reteaua noastra) daca gasim cereri sa ne conectam

    if (listen(socket_fd,5) !=0 )
    {
        perror("Error: listening for clients failed");
        exit(402);
    }


    signal(SIGCHLD,SIG_IGN);


    while(1)
    {


        //aici o sa acceptam conexiuni de la clienti;

        client_fd = accept(socket_fd,(struct sockaddr*)&address, &address_length);

        if(client_fd < 0)
        {
            perror("Error: failed to accept a connection with a client.");
            exit(403);
        }


        //aici, vom crea un nou proces copil, pentru a gestiona fiecare client separat

        int pid = fork();

        if (pid >0)
        {

            close(client_fd);

            //aici suntem in procesul parinte; nu ne intereseaza nimic aici, deci o sa inchidem conexiunea la client; vom umbla doar in procesul copil;
            //practic, procesul parinte inchide conexiunea si se duce inapoi in bucla sa mai astepte conexiuni;
        }

        else{

            close(socket_fd);


            int is_authenticated = 0;
            //aici suntem in copil; inchidem socket-ul de listen ca sa nu mai gaseasca conexiuni, si se ocupa doar de cel curent

            while(1)
            {

                
                char buffer[1024];
                struct ClientRequest peer;
                memset(&peer, 0, sizeof(struct ClientRequest));

                memset(buffer,0,sizeof(buffer));

                int bytes_read = read(client_fd,buffer,sizeof(buffer) - 1); // aici citim de la client ce se trimite;

                if (bytes_read <=0)
                {
                    printf("Client disconnected.");
                    break;
                }


                buffer[bytes_read] = '\0';

                char command_copy[1024];

                strcpy(command_copy,buffer); // am creat o copie a buffer-ului ca sa ne asiguram ca avem originalul intact;
                


                char *command_token = strtok(command_copy," "); //am impartit comanda in comanda principala si parametrii

                //Parametrii sunt de forma PARAMETER=VARIABLE;


                if (command_token == NULL) {

                    char *empty_cmd_reply = "400 BAD SYNTAX: COMMAND EMPTY.";
                    send(client_fd, empty_cmd_reply, strlen(empty_cmd_reply), 0);
                    continue; 
                }

                //comanda LOGIN primeste un USER si un PASS, si verifica daca ambele sunt corecte

                if(strcmp(command_token,"LOGIN") == 0)
                {
                  
                    strcpy(peer.command,"LOGIN");
                    char *arg_tok = strtok(NULL, " ");



                    while(arg_tok != NULL)
                    {
                        char *equal_sign = strchr(arg_tok,'=');

                        if( equal_sign != NULL )
                        {

                            *equal_sign = '\0';
                            char *key = arg_tok;
                            char *value = equal_sign + 1;

                            if(strcmp(key,"USER") == 0) strcpy(peer.username,value);
                            else if (strcmp(key,"PASS") == 0) strcpy(peer.password,value);

                        }

                        arg_tok = strtok(NULL, " ");

                    }

                    printf("Auth request for: %s\n",peer.username);

                    if(validate_login(peer.username,peer.password)){

                        is_authenticated = 1;

                        char *login_reply = "200 LOGIN OK";

                        send(client_fd, login_reply, strlen(login_reply),0);

                        printf("User '%s' has logged in.\n", peer.username);

                        
                    }

                    else {

                        char *login_reply = "403 LOGIN FAILED";

                        send(client_fd, login_reply, strlen(login_reply),0);

                        printf("User '%s' has failed to log in.\n", peer.username);


                    }

                }

                

                else if (strcmp(command_token,"SEARCH") == 0)
                {

                    if(is_authenticated == 0)
                    {
                        char *msg = "401 UNAUTHORIZED. PLEASE LOGIN FIRST.";

                        send(client_fd, msg, strlen(msg), 0);
                        continue;

                    }

                    strcpy(peer.command,"SEARCH");

                    char *arg_tok = strtok(NULL, " ");

                    while(arg_tok!=NULL){


                        char *equal_sign = strchr(arg_tok,'=');

                        if( equal_sign != NULL )
                        {

                            *equal_sign = '\0';
                            char *key = arg_tok;
                            char *value = equal_sign + 1;

                            if(strcmp(key,"REGEX") == 0)
                            {
                                if(value[0] == '"')
                                {
                                    strcpy(peer.regex_pattern, value+1);
                                    
                                }
                                else{

                                    strcpy(peer.regex_pattern, value);

                                }

                                int len = strlen(peer.regex_pattern);


                                if(len > 0 && peer.regex_pattern[len-1] == '"')
                                {
                                    peer.regex_pattern[len-1] = '\0';

                                }
                            }

                            else if (strcmp(key,"TYPE") == 0){
                                strcpy(peer.file_type,value);
                            }

                            else if (strcmp(key,"SIZE_MIN") == 0)
                            {
                                peer.min_size = atol(value);
                            }

                            else if (strcmp(key,"SIZE_MAX") == 0)
                            {
                                peer.max_size = atol(value);
                            }


                        }

                            arg_tok = strtok(NULL, " ");

                    }


                    printf("COMMAND SEARCH REGEX: %s, MINSIZE: %ld, MAXSIZE: %ld, FILETYPE: %s\n",peer.regex_pattern,peer.min_size,peer.max_size,peer.file_type);

                    char search_result[4096] = "";


                    //nevoie de astea ca sa stim ce fisiere am gasit
                    DIR *dir;

                    struct dirent *entry;
                    struct stat file_stats;
                    regex_t regex;
                    int regex_compiled = 0;
                    int files_found = 0;

                    //compilam regex daca exista

                    if(strlen(peer.regex_pattern) > 0)
                    {
                        //reg_icase = case insensitive, reg_extended = syntaxa extinsa
                        if(regcomp(&regex, peer.regex_pattern, REG_EXTENDED | REG_ICASE) == 0)
                        {
                            regex_compiled=1;
                        }

                        else {
                            char *err = "404 BAD REGEX SYNTAX";
                            send(client_fd, err, strlen(err), 0);
                            continue;
                        }
                    }

                    //deschidem directorul cu fisierele 
                    dir = opendir("./shared_files");

                    if(dir == NULL)
                    {
                        char *err = "404 COULD NOT FIND DIRECTORY";
                        send(client_fd,err,strlen(err),0);

                    }

                    else{

                        //cat timp citim din director
                        while((entry = readdir(dir)) != NULL)
                            {

                                //ignoram fisierele . si ..
                                if(strcmp(entry->d_name,".") == 0 || strcmp(entry->d_name,"..") == 0)
                                {
                                    continue;
                                }

                                char full_path[512];

                                //construit calea completa pentru stat -> practic scriem fisierele ca fiind "./shared_files/file_name"
                                snprintf(full_path,sizeof(full_path), "./shared_files/%s", entry->d_name);


                                //stat cauta in path (la noi, full path) fisierul specificat, si scrie in structura file_stats size si nume etc
                                if(stat(full_path,&file_stats) == 0 ){

                                    int match = 1;
                                    

                                    if(peer.min_size > 0 && file_stats.st_size < peer.min_size) match = 0;
                                    
                                    if(peer.max_size > 0 && file_stats.st_size > peer.max_size) match = 0;

                                    if(regex_compiled && match == 1)
                                    {
                                        //returneaza 0 daca gaseste potrivire
                                        if(regexec(&regex,entry->d_name,0,NULL,0) !=0 ){
                                            match = 0;
                                        }

                                    }

                                    if (match){

                                        char file_info[512];

                                        //in file info bagam numele fisierului si cati bytes are
                                        snprintf(file_info, sizeof(file_info),"%s\t%ld bytes\n", entry->d_name, file_stats.st_size);


                                        if(strlen(search_result) + strlen(file_info) < sizeof(search_result) - 1){

                                            strcat(search_result,file_info);

                                            files_found++;

                                        }

                                    }

                                }

                            }

                            closedir(dir);

                    }

                    if(regex_compiled) {

                        regfree(&regex);
                    }

                    if (files_found > 0)
                    {
                        send(client_fd, search_result, strlen(search_result), 0);
                    }

                    else{

                        char *msg = "404 ERROR NO FILES FOUND";

                        send(client_fd,msg,strlen(msg),0);

                    }


                }

                else if (strcmp(command_token,"GETFILE") == 0)
                {


                    if(is_authenticated == 0)
                    {
                        char *msg = "401 UNAUTHORIZED. PLEASE LOGIN FIRST.";

                        send(client_fd, msg, strlen(msg), 0);
                        continue;

                    }

                    strcpy(peer.command, "GETFILE");

                    char *arg_tok = strtok(NULL," ");

                    //parsam argumentele sa gasim FILENAME

                    while(arg_tok != NULL)
                    {

                        char *equal_sign = strchr(arg_tok, '=');

                        if(equal_sign != NULL) {
                            *equal_sign = '\0';

                            char* key = arg_tok;
                            char *value = equal_sign + 1;

                            if(strcmp(key,"FILENAME") == 0)
                            {
                                //daca numele este intre ghilimele, le scoatem

                                if(value[0] == '"') strcpy(peer.filename_request, value+1);
                                else strcpy(peer.filename_request, value);

                                //scoatem ghilimeaua de la final

                                int len = strlen(peer.filename_request);
                                if(len>0 && peer.filename_request[len-1] == '"')
                                    peer.filename_request[len-1] = '\0';
                            }
                        }

                        arg_tok = strtok(NULL," ");

                    }

                    printf("Client requested file: %s\n", peer.filename_request);

                    char full_path[512];

                    snprintf(full_path,sizeof(full_path),"./shared_files/%s",peer.filename_request);

                    FILE *fp = fopen(full_path, "rb"); //RB = read binary

                    if (fp == NULL) {
                        char *err_msg = "404 FILE NOT FOUND";
                        send(client_fd, err_msg, strlen(err_msg), 0);
                    }
                    else {

                        //aflam marimea fisierului
                        fseek(fp, 0L, SEEK_END);
                        long file_size = ftell(fp);
                        rewind(fp); //ne intoarcem la inceputul fisierului


                        //trimitem headerul
                        char header[128];
                        sprintf(header, "FOUND %ld", file_size);
                        send(client_fd, header, strlen(header), 0);


                        //asteptam putin ca clientul sa proceseze headerul (daca nu, crapa)
                        usleep(100000);
                        
                        //trimitem continutul fisierului (in chunk-uri)
                        char file_buffer[1024];
                        int bytes_read;
                        while((bytes_read=fread(file_buffer,1,sizeof(file_buffer), fp)) >0 ) {

                            send(client_fd,file_buffer,bytes_read,0);
                        }

                        fclose(fp);

                        printf("File sent sucessfully!\n");

                    }


                }

                else if (strcmp(command_token,"QUIT") == 0)
                {
                    char *quit_reply = "203 QUIT OK";

                    send(client_fd,quit_reply,strlen(quit_reply),0);

                    break;

                }

                else{   

                    char *idk_command = "COMMAND NOT RECOGNIZED.";
                    send(client_fd,idk_command,strlen(idk_command),0);


                }


            }

            close(client_fd);
            exit(0);

        }


    }

    close(socket_fd);
    return 0;

}