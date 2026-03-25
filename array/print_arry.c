#include<stdio.h>
void main()
{
    int a[5],i,ele;
    ele=sizeof(a)/sizeof(a[0]);

    printf("Enter the array ele..\n");
    for(i=0;i<ele;i++)
    scanf("%d",&a[i]);

    for(i=0;i<ele;i++)
    printf("%d ",a[i]);
    printf("\n");

    int *ptr;
    ptr=a;

    for(i=0;i<ele;i++)
    printf("%d ",*(ptr + i));   //p[i],*ptr++
}