#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <curl/curl.h>


struct memory {
	char *response;
	size_t size;
};

static size_t cb(char *data, size_t size, size_t nmemb, void *clientp)
{
	size_t realsize = size * nmemb;
	struct memory *mem = clientp;
	
	char *ptr = realloc(mem->response, mem->size + realsize + 1);
	if(!ptr)
		return 0;  /* out of memory */
	
	mem->response = ptr;
	memcpy(&(mem->response[mem->size]), data, realsize);
	mem->size += realsize;
	mem->response[mem->size] = 0;
	
	return realsize;
}
void leertoken(const char *ruta, char *destino, size_t tam)
{
	FILE *fp = fopen(ruta, "r");
	destino[0] = '\0';
	if (fp != NULL) {
		if (fgets(destino, (int)tam, fp) != NULL) {
			destino[strcspn(destino, "\r\n \t")] = '\0';
		}
		fclose(fp);
	}
}

 void espaciosurl(const char *inicio, char *destino, size_t tam)
{
	size_t i=0;
	size_t j=0;
	while (inicio[i] != '\0' && j + 4 < tam) {
		if(inicio[i]==' '){
			destino[j++]='%';
			destino[j++]='2';
			destino[j++]='0';
		} else {
			destino[j++] =inicio[i];
		}
		i++;
	}
	destino[j] = '\0';
}

void registrar_log(long long hora, const char *nombre, const char *mensaje)
{
	FILE *fp = fopen("registro.txt", "a");
	fprintf(fp, "%lld / %s / %s\n", hora, nombre, mensaje);
	fclose(fp);
}

int main(int argc, char *argv[])
{
	char token[128] = "";
	leertoken("token.env", token, sizeof(token));
	
	CURLcode res;
	CURL *curl = curl_easy_init();
	long long offset = 0;
	
	curl_easy_setopt(curl, CURLOPT_CAINFO, "curl-ca-bundle.crt");
	curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, cb);
	
	while (1) {
		char get_url[512];
		snprintf(get_url, sizeof(get_url),
				 "https://api.telegram.org/bot%s/getUpdates?offset=%lld",
				 token, offset);
		
		struct memory chunk = {0};
		curl_easy_setopt(curl, CURLOPT_URL, get_url);
		curl_easy_setopt(curl, CURLOPT_WRITEDATA, (void *)&chunk);
		
		res = curl_easy_perform(curl);
		if (res != 0)
			printf("Error Codigo: %d\n", res);
		
		printf("%s\n", chunk.response);
		
		char *p_upd=strstr(chunk.response,"\"update_id\":");
		if (p_upd!=NULL) {
			long long update_id=0;
			sscanf(p_upd+12,"%lld",&update_id);
			offset = update_id + 1;
			
			long long chat_id=0;
			char *p_chat=strstr(chunk.response,"\"chat\":"); 
			char *p_id=strstr(p_chat,"\"id\":");
			sscanf(p_id+5,"%lld",&chat_id);
			
			char first_name[128]="";
			char *p_fname=strstr(p_chat,"\"first_name\":\"");
			p_fname+=14;
			size_t k=0;
			while (p_fname[k]!='"' &&k< sizeof(first_name)-1){
				first_name[k]=p_fname[k];
				k++;
			}
			first_name[k]='\0';
			
			long long fecha_unix=0;
			char *p_date=strstr(chunk.response,"\"date\":");
			sscanf(p_date+7,"%lld", &fecha_unix);
			
			char texto_recibido[250]="";
			char *p_text=strstr(chunk.response,"\"text\":\"");
			p_text += 8;
			size_t m = 0;
			while (p_text[m]!='"'&&m< sizeof(texto_recibido)-1) {
				texto_recibido[m]=p_text[m];
				m++;
			}
			texto_recibido[m]='\0';
			
			registrar_log(fecha_unix, first_name, texto_recibido);
			
			char respuesta[256]="";
			 struct memory fer_chunk={0};
			 CURL *curl_fer=curl_easy_init();
			 curl_easy_setopt(curl_fer,CURLOPT_CAINFO,"curl-ca-bundle.crt");
			 curl_easy_setopt(curl_fer,CURLOPT_URL,"https://api.argentinadatos.com/v1/feriados/2026");
		 curl_easy_setopt(curl_fer,CURLOPT_WRITEFUNCTION,cb);
			  curl_easy_setopt(curl_fer,CURLOPT_WRITEDATA,(void *)&fer_chunk);
			 curl_easy_perform(curl_fer);

			 curl_easy_cleanup(curl_fer);
			 char fecha_feriado[32]="";
			 char *p_fec = strstr(fer_chunk.response,"\"fecha\": \"2026-12-");
			 sscanf(p_fec+10,"%10s",fecha_feriado);
			char nombre_feriado[128]="";
			 char *p_nom=strstr(p_fec,"\"nombre\": \"");
		         p_nom +=11;
			 size_t n=0;
			 while (p_nom[n]!='"'&&n<sizeof(nombre_feriado)-1){
				nombre_feriado[n]=p_nom[n];
			     n++;
				 }
			 nombre_feriado[n]='\0';
			 snprintf(respuesta, sizeof(respuesta),"Proximo feriado: %s (%s)",nombre_feriado,fecha_feriado);
			 free(fer_chunk.response);
			if (respuesta[0]!='\0') {
				char respuesta_url[512];
				espaciosurl(respuesta, respuesta_url, sizeof(respuesta_url));
				
				char env_url[1024];
				snprintf(env_url, sizeof(env_url),
						 "https://api.telegram.org/bot%s/sendMessage?chat_id=%lld&text=%s",
						 token,chat_id, respuesta_url);
				
				struct memory env_chunk={0};
				curl_easy_setopt(curl,CURLOPT_URL, env_url);
				curl_easy_setopt(curl,CURLOPT_WRITEDATA,(void *)&env_chunk);
				
				
				curl_easy_perform(curl);
				printf("%s\n",env_chunk.response);
				registrar_log(fecha_unix,"BOT",respuesta);
				free(env_chunk.response);
			}
		}
		
		free(chunk.response); 
		sleep(2);
	}
	
	curl_easy_cleanup(curl);
}
