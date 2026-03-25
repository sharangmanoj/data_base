#include<stdio.h>
void main()
{
    int a[]={1,2,3,4,5},i,j,num=3,ele;
    ele=sizeof(a)/sizeof(a[0]);
//ele=5;
    // for(i=0;i<ele;i++)     //perticular numcampare and delete
    // {
    //     if(a[i]==num)
    //     {
    //         for(j=i;j<ele;j++)
    //         {
    //             a[j]=a[j+1];
    //         }
    //         ele--;
    //         i--;
    //     }
    // }
    int pos;

    printf("Enter pos which u want to del ele\n");
    scanf("%d",&pos);

   
    for(i=pos;i<ele;i++)
    {
        a[i]=a[i+1];
    }
   ele--;
    for(i=0;i<ele;i++)
    printf("%d ",a[i]);
}