#include<stdio.h>
void main()
{
    int a[10]={7,4,8,7,1,3,1,8,4,6},L,S,SS,SL,ele,i;

    if(a[0]>a[1])
    {
        L=a[0];
        SL=a[1];
        S=a[0];
        SS=a[1];
    }
    else{
        L=a[1];
        SL=a[0];
        S=a[1];
        SS=a[0];
    }
    for(i=0;i<ele;i++)
    printf("%d",a[i]);
    printf("\n");
    for(i=0;i<ele;i++)
    {
        if(a[i]>L)
        {
            SL=L;
            L=a[i];
        }
        else if (a[i]>SL)
        {
            if(a[i]!=L)
            SL=a[i];
        }
        else if (a[i]<S)
        {
            SS=S;
            S=a[i];
        }
        else if (a[i]<SS)
        {
            if(a[i]!=S)
            SS=a[i];
        }
        
        printf("L=%d SL=%d S=%d SS=%d\n",L,SL,S,SS);
        
    }
}