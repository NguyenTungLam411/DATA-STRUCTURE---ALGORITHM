#include <iostream>
using namespace std; 

const int maxn = 20; 
int stack[maxn];
int size_stack = 0; 
int top = -1;

void push(int x){
    if (top == maxn - 1 || top > maxn - 1){
        cout << "Stack overflow ! " << endl;
        return; 
    }else{
        top++;
        stack[top] = x;
        size_stack++;
    }
}

void pop(){
    if (top == -1 || top < -1){
        cout << "Stack is empty ! Cannot pop " << endl;
    }else{
        cout << stack[top] << endl;
        top-- ; 
        size_stack--;
        
    }
}

void check_top(){
    if (top == -1 || top < -1){
        cout << "Stack is empty ! No top " << endl;
    }else{
        cout << "top = " << top << " ; value at top : " << stack[top] << " ; size = " << size_stack << " . " << endl;
        
    }
}


int main(){
    

    push(1);
    push(2);
    push(3);
    check_top();
    pop(); // 3
    check_top();
    push(4);
    push(5);
    check_top();
    pop(); // 5
    check_top();
    

    return 0; 
}