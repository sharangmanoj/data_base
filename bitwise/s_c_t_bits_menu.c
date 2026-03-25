#include <stdio.h>
void main()
{
    int num,pos,op,c=0,a=0;

A1: printf("\nSelect your choice \n1.Set bit\n2.Clear bit\n3.Toggle bit\n");
    scanf("%d",&op); 

L1: printf("Enter the number and pos\n");
    scanf("%d %d",&num,&pos);

    if(pos>=0 && pos<=31)
    {
        if(op == 1)
        {
            num|=1<<pos;
            printf("After Set particuller bit num = %d\n",num);
            printf("Binary :\n");
            for(pos=31;pos>=0;pos--)
            {
                printf("%d", num>>pos&1);
            }
            printf("\n");

            a++;
            if(a<3)
            goto A1;
        }

        else if(op == 2)
        {
            num&=~(1<<pos);
            printf("After Clear particuller bit num=%d\n",num);
            printf("Binary :\n");
            for(pos=31;pos>=0;pos--)
            {
                printf("%d", num>>pos&1);
            }
            printf("\n");

            a++;
            if(a<3)
            goto A1;
        }

        else if(op == 3)
        {
            num^=1<<pos;
            printf("After Toggle particuller bit num=%d\n",num);
            printf("Binary :\n");
            for(pos=31;pos>=0;pos--)
            {
                printf("%d", num>>pos&1);
            }
            printf("\n");

            a++;
            if(a<3)
            goto A1;
        }

        else 
        {
            printf("Wrong pos can u type again");
            c++;
            if(c<3)
            goto L1;
        }
    }

    
}