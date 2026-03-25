#include <stdio.h>
void main()
{
    int a[10] = {1,3,5,7,1,2,3,5,8,1},ele,i,j,k;
    ele = sizeof(a)/sizeof(a[0]);

    for(i=0;i<ele;i++)
    {
        for(j=i+1;j<ele;j++)
        {
            if(a[i] == a[j])
            {
                for(k=j;k<ele-1;k++)
                {
                    a[k]=a[k+1];
                }
                j--;
                ele--;
            }
            
        }
    }

    for(i=0;i<ele;i++)
        printf("%d ",a[i]);
}