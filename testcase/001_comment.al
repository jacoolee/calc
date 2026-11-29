// result: 0124
// comment
printf(0 // comment - reuse prev state for following line
      );
printf(1); // comment - normal case
printf( (/* comment */ 2) );

/*
print(3);
*/

printf(4);
