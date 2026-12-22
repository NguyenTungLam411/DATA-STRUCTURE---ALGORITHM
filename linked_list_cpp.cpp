#include <iostream>
using namespace std; 


struct Node{
    int data;
    Node* next; 
};

Node* head; 
int node_count = 0;

Node* createNewNode(int x){
    Node* node1 = (Node*)malloc(sizeof(Node));
    node1->data = x; 
    node1->next = nullptr; 
    return node1; 
}

void InsertAtTail(int x){
    Node* node1 = createNewNode(x);
    node_count++;
    if (head == nullptr){
        head = node1; 
    }
    else{
        Node* temp = head; 
        
        while(temp->next != nullptr){
            temp = temp->next;
        }
        temp->next = node1; 
    }
}


void Reverse(){

    if (head == nullptr){
        cout << "Empty Linked List" << endl;
        return; 
    } else if (head ->next == nullptr){
        return;
    }
    
    else{

        Node* slow = head; 
        Node* fast = head->next;

        Node* temp = nullptr;

        slow->next = nullptr;

        while(fast->next != nullptr){
            temp = fast->next;
            fast->next = slow; 
            slow = fast; 
            fast = temp;
        
        }
        fast->next = slow;


        head = fast;
    }    
}


void InsertAt_nth(int x, int n) {
    if (n < 0 || n > node_count) {
        cout << "Invalid Index !" << endl;
        return;
    }

    Node* node1 = createNewNode(x);

    if (n == 0) {
        node1->next = head;
        head = node1;
    } else {
        Node* ptr = head;
        // 1 --- > n - 1 ~ 0 ---> n - 2
        for (int i = 0; i <= n - 2; i++) {
            ptr = ptr->next;
        }
        node1->next = ptr->next;
        ptr->next = node1;
    }

    node_count++;
}




void Print(){
    if (head == nullptr){
       cout << "The Linked List is empty ! " << endl;
       return; 
    }else{
        Node* ptr = head; 
        while (ptr != nullptr){
            cout << ptr->data << " "; 
            ptr = ptr->next; 
        }
        cout << endl;
    }
}



int main(){
    
    InsertAtTail(1);
    Print();// 1 
    Reverse();
    Print();// 1 
    cout << "node_count = " << node_count << endl; // node_count = 1


    InsertAtTail(2);
    InsertAtTail(3);
    Print(); //1 2 3
    cout << "node_count = " << node_count << endl; // node_count = 3
    Reverse();
    Print();// 3 2 1  
    cout << "node_count = " << node_count << endl; // node_count = 3
    Reverse(); 

    InsertAtTail(4);
    Print(); //1 2 3 4   
    Reverse();
    Print(); //4 3 2 1

    
    InsertAt_nth(5, 0);
    Print(); //5 4 3 2 1  
    cout << "node_count = " << node_count << endl;  // node_count = 5

    InsertAt_nth(6, 3);
    Print(); //5 4 3 6 2 1 
    cout << "node_count = " << node_count << endl; //  node_count = 6

    Reverse();

    Print(); //1 2 6 3 4 5    
    cout << "node_count = " << node_count << endl;



    return 0; 
}