
#include "video.h"

char *urllist[MAX_DOWNLOAD_SITES];
char *list2d[MAX_DOWNLOAD_SITES][MAX_ARGUMENTS];

int end_of_list;

char *b, *r;

char* LoadFile(char *s)
{
	int t, size;
	char* buffer;

	FILE *fh=fopen(s,"r");
    if (fh==NULL) return NULL;
    
    // get file size
    fseek(fh,0,2);
    size=ftell(fh);
    if (size==0) return NULL;

    // allocate buffer
    buffer = malloc(size+1);
    if (buffer==NULL) return NULL;
    
    // read file into buffer & close
    rewind(fh);
    t=fread(buffer,1, size, fh);
    if (t!=size) printf("Error: file size: %d read: %d\n",size,t);
    fclose(fh);

	buffer[size]=0;
	return buffer;
}

void LoadVideoDescriptors(char *s)
{
	int i=0, j;
	
 	r = b = LoadFile(s);

	if (r)
	{	
		//printf("urls.list loading successful (%s)\n", s);
		/* one site per line (the last line may lack its newline) */
		while ((*r!=0) && (i < MAX_DOWNLOAD_SITES-1))
		{		
			if (*r=='\n') { r++; continue; }	// skip empty lines
			urllist[i++] = r;
			while ((*r!=0) && (*r!='\n')) r++;
			
			if (*r) *r++=0;
		}	
	}
	else printf("Error loading urls.txt\nFile: %s\n", s);

	if ((i>=1) && (strlen(urllist[i-1])==0)) i-=1;
	urllist[i]=NULL;
	end_of_list = i;

	// make list2d
	for (j=0; j<i; j++)
	{
		int n=0;
		r = urllist[j];
		
		do
		{
			list2d[j][n++]=r++;
			while ((*r!=0) && (*r!=',')) r++;
			if (*r==',') *r++=0;			
		} while ((*r!=0) && (n < MAX_ARGUMENTS-1));	// room for the NULL at the end
		
		list2d[j][n]=NULL;
	}

/*	
	for (int j=0; j<end_of_list; j++)
	{
		if (list2d[j][0]) printf("entry: %u\n", j);
		for (int i=0; i<MAX_ARGUMENTS; i++)
		{
			if (list2d[j][i]) printf("%u: >%s< ", i, list2d[j][i]);
		}
		if (list2d[j][0]) printf("\n");	
	}
*/
}

int URLInList(char* url)
{
	int i=end_of_list;

	while (i--)
	{
//		printf("url: %s <=> %s\n", url, list2d[i][0]);
		if (strstr(url, list2d[i][0])) return i+1;
	}
	return 0;
}

void FreeVideoDescriptors(void)
{
	free(b);
}
