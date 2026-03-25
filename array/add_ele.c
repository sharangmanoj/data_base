#include <stdio.h>
void main()
{
    int a[10]={7,8,9,1,2,5},ele,i,j,k,pos;
    ele=6;

    printf("enter the pos where u can add ele..\n");
    scanf("%d",&pos);


        for(j=ele-1;j>=pos;j--)
        {
            a[j+1]=a[j];
        }
        a[pos]=4;
        ele++;
    
    
    for(i=0;i<ele;i++)
    printf("%d ",a[i]);
    printf("\n");

    printf("After add sorting the ele\n");
    for(i=0;i<ele-1;i++)
    {
        for(j=0;j<ele-1-i;j++)
        {
            if(a[j]>a[j+1])
            {
                k=a[j];
                a[j]=a[j+1];
                a[j+1]=k;
            }
        }
    
    }
    for(i=0;i<ele;i++)
    printf("%d ",a[i]);
    printf("\n");
}