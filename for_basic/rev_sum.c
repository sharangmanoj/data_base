#include <stdio.h>
void main()
{
    int n=123456,rev=0;

    for(;n>0;n=n/10)
    {
       // rev = rev*10 + n%10;   //cheak reverse
        rev = rev + n%10;             //sum
    }

    printf("%d\n",rev);
}