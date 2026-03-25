#include<stdio.h>
void main()
{
    int a[10]={1,3,4,7,8,9,4,9,1,7},ele,i,j,k;
    ele=sizeof(a)/sizeof(a[0]);

    for(i=0;i<ele;i++)              //3 for llop
    {
        for(j=i+1;j<ele;j++)
        {
            if(a[i]==a[j])
            {
                for(k=j;k<ele;k++)
                {
                    a[k]=a[k+1];
                }
                j--;
                ele--;
            }
        }
    }
    // for(i = 0; i < ele; i++)
    // {
    //     for(j = i + 1; j < ele; j++)
    //     {
    //         if(a[i] == a[j])
    //         {
    //             a[j] = a[ele - 1]; // replace with last element
    //             ele--;             // reduce size
    //             j--;               // check same index again
    //         }
    //     }
    // }

    printf("after remove duplicate\n");
    for(i=0;i<ele;i++)
    printf("%d ",a[i]);
}