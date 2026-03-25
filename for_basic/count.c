#include <stdio.h>
int main()
{
    int n=12345,c=0,i;

    for(;n>0;n=n/10)
    {
        c++;
    }
    printf("%d\n",c);
    return 0;
}