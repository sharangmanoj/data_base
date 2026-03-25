#include <stdio.h>
void main()
{
    int n,rev=0,t,start=10,end=100,c=0;

    for(t=start;t<=end;t++)
    {
        for(n=t,rev=0;n>0;n=n/10)
        {
                rev=rev*10 + n%10;
                
        }
        if(t==rev)
        {
            c++;
            if(c%2==0)
                printf("palindrom %d\n",t);
        }
        
    }
}