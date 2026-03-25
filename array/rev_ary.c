#include<stdio.h>
void main()
{
    int a[6],ele,i,j,t;
    ele=sizeof(a)/sizeof(a[0]);

    printf("Enter the ele..\n");
    for(i=0;i<ele;i++)
    scanf("%d",&a[i]);

    // for(i=0,j=ele-1;i<j;i++,j--)       //reverse
    // {
    //     t=a[i];
    //     a[i]=a[j];
    //     a[j]=t;
    // }

    // for(i=0;i<ele/2;i++)               // half reverse
    // {
    //     t=a[i];
    //     a[i]=a[i+3];
    //     a[i+3]=t;
    // }

    for(i=0;i<ele;i=i+2)
    {
        t=a[i];
        a[i]=a[i+1];
        a[i+1]=t;
    }

    printf("\nafter rev\n");
    for(i=0;i<ele;i++)
    printf("%d ",a[i]);
}