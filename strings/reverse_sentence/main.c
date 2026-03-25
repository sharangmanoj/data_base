#include<stdio.h>
int main()
{
    char str[]="reverse a sentence in a pragraph";

    int len,i;
    for( i=0;str[i];i++);
    len=i;
    char temp;
    for(int i=0,j=len-1;i<j;i++,j--)
    {
        temp=str[i];
        str[i]=str[j];
        str[j]=temp;
    }

    for(int i=0;i<len;i++)
    printf("%c",str[i]);
    printf("\n");
    int flag=0;
    char t,j,k;
    for(int i=0;i<len;i++)
    {
         if(str[i] == " ")
         {
            for(j=i,k=0;k<j;j--,k++)
            {
                temp=str[j];
                str[j]=str[k];
                str[k]=temp;
            } 

         }
    }
 for(int i=0;i<str[i];i++)
    printf("%c",str[i]);
        return 0;
}