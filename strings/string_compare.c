#include <stdio.h>
#include <string.h>

// Function to compare two strings manually
int stringCompare(char *str1, char *str2) {
    while (*str1 != '\0' && *str2 != '\0') {
        if (*str1 != *str2) {
            return (*str1 > *str2) ? 1 : -1;
        }
        str1++;
        str2++;
    }
    
    if (*str1 == '\0' && *str2 == '\0') {
        return 0;  // Strings are equal
    } else if (*str1 == '\0') {
        return -1; // str1 is shorter
    } else {
        return 1;  // str2 is shorter
    }
}

int main() {
    char str1[100];
    char str2[100];
    int result;
    
    printf("===== String Comparison Program =====\n\n");
    
    // Input strings from user
    printf("Enter first string: ");
    fgets(str1, sizeof(str1), stdin);
    
    printf("Enter second string: ");
    fgets(str2, sizeof(str2), stdin);
    
    // Remove newline characters if present
    str1[strcspn(str1, "\n")] = 0;
    str2[strcspn(str2, "\n")] = 0;
    
    // Method 1: Using built-in strcmp function
    printf("\n--- Using strcmp() function ---\n");
    result = strcmp(str1, str2);
    
    printf("String 1: \"%s\"\n", str1);
    printf("String 2: \"%s\"\n", str2);
    printf("Result: %d\n", result);
    
    if (result == 0) {
        printf("✓ Both strings are EQUAL\n");
    } else if (result < 0) {
        printf("✓ String 1 is LESS than String 2\n");
    } else {
        printf("✓ String 1 is GREATER than String 2\n");
    }
    
    // Method 2: Using manual comparison function
    printf("\n--- Using Manual Comparison ---\n");
    result = stringCompare(str1, str2);
    printf("Result: %d\n", result);
    
    if (result == 0) {
        printf("✓ Both strings are EQUAL\n");
    } else if (result < 0) {
        printf("✓ String 1 is LESS than String 2\n");
    } else {
        printf("✓ String 1 is GREATER than String 2\n");
    }
    
    // Additional comparisons
    printf("\n--- Length Comparison ---\n");
    printf("Length of String 1: %lu\n", strlen(str1));
    printf("Length of String 2: %lu\n", strlen(str2));
    
    return 0;
}
