#include <iostream>
#include <vector>
#include <string>
#include <algorithm>
#include <sstream>
#include <set>
#include <unordered_map>
#include <stdexcept>
#include <queue>

using namespace std;

set<string> ALLOWED_INPUTS = {
    "TASK",
    "DEPEND",
    "REQUIRE",
    "RESOURCE",
    "RUN",
    "STATUS",
    "ORDER",
    "FAIL",
    "RETRY",
    "END"
};

struct Resource_usage{
    string resource_name_used; 
    int capacity_used;
};

struct Resource{
    string name; // name of the resource
    int total_capacity; // total capacity of the resource
};

struct Task{
    string id;
    int duration;
    int priority=0;
    vector<string> deps;
    Resource_usage resource_taken; // resources required
    bool fail=0;
    int retries=0; // retries will only come into picture if there is any failure of the task
    // If the retries are 0, then definitely the task will be marked as failed and the dependents of this task will fail too
};

vector<string> input_func(string line){
    stringstream ss(line);
    string token;
    vector<string>ans;
    while(getline(ss,token,' ')){
        ans.push_back(token);
    }
    return ans;
}

void print_tasks(const unordered_map<string,Task>& tasks){
    for(auto it:tasks){
        cout<<"Task ID: "<<it.second.id<<" Duration: "<<it.second.duration<<" Priority: "<<it.second.priority<<endl;
        if(!it.second.deps.empty()){
            cout<<"Dependencies: ";
            for(auto dep:it.second.deps){
                cout<<dep<<" ";
            }
            cout<<endl;
        }
    }

}

// now we need to make the graph and also need to check the dependency

struct cmp{
    bool operator()(const Task&a, const Task&b)const{
        if(a.priority==b.priority){
            return a.id>b.id;
        }
        return a.priority < b.priority;
    }
};

unordered_map<string,int> generate_indegree(const unordered_map<string,Task>& tasks){
    unordered_map<string,int> indegree;
    for(auto it:tasks){
        string id=it.first;
        vector<string> dependency_vector=it.second.deps;
        for(auto s:dependency_vector){
            indegree[id]++;
        }
        if(indegree.find(id)==indegree.end()){
            indegree[id]=0;
        }
    }
    return indegree;
}

unordered_map<string,vector<string>> generate_graph(const unordered_map<string,Task>& tasks){
    unordered_map<string,vector<string>> graph;
    for(auto it:tasks){
        string id=it.first;
        vector<string> dependency_vector=it.second.deps;
        for(auto s:dependency_vector){
            graph[s].push_back(id);
        }
        if(graph.find(id)==graph.end()){
            graph[id]={};
        }
    }
    return graph;
}

vector<string> order_status(unordered_map<string,Task>& tasks){
    // we first need to check if there exists a cycle or not!
    if(tasks.empty()){
        throw runtime_error("User has not entered any task!");
    }
    vector<string> ans;
    unordered_map<string,int> indegree=generate_indegree(tasks);
    unordered_map<string,vector<string>> graph=generate_graph(tasks);
    priority_queue<Task,vector<Task>,cmp> pq;
    for(auto it:indegree){
        if(it.second==0){
            pq.push(tasks[it.first]);
        }
    }
    while(!pq.empty()){
        Task curr=pq.top();
        pq.pop();
        ans.push_back(curr.id);
        for(auto it:graph[curr.id]){
            // now I will be iterating on the neighbours of this id
            indegree[it]--;
            if(indegree[it]==0){
                pq.push(tasks[it]);
            }
        }
    }
    // now I have the toposort
    if(ans.size()!=tasks.size()){
        // we report and skip this part
        return {"CYCLE DETECTED"};
    }
    return ans;
}

void propagate_failure(
    string id,
    unordered_map<string, vector<string>>& graph,
    unordered_map<string,int>& status,
    int time
){
    queue<string> q;
    q.push(id);

    while(!q.empty()){
        string curr = q.front(); q.pop();

        for(auto &nbr : graph[curr]){
            if(status[nbr] != 0) continue;

            status[nbr] = -2; // dependency_failed

            q.push(nbr);
        }
    }
}
// this function ensures that the dependents are marked as -2 in the status map


// scheduling on the basis of priority and also on the basis of resources available and also on the basis of dependencies
// let us first implement this considering only one resource and then we will move on to multiple resources
vector<pair<string,pair<int,int>>> schedule_tasks(
    unordered_map<string,Task>& tasks,
    unordered_map<string,Resource>& resources,
    unordered_map<string,int>& status)
{
    vector<string> topo_order = order_status(tasks);
    if(topo_order.size()==1 && topo_order[0]=="CYCLE DETECTED"){
        cout<<"CYCLE DETECTED"<<endl;
        return {};
    }

    auto indegree = generate_indegree(tasks);
    auto graph = generate_graph(tasks);

    priority_queue<Task,vector<Task>,cmp> ready;

    for(auto &it:indegree){
        if(it.second==0){
            ready.push(tasks[it.first]);
        }
    }

    struct RunningTask{
        string id;
        int finish_time;
    };

    struct finish_cmp{
        bool operator()(const RunningTask &a,const RunningTask &b)const{
            return a.finish_time > b.finish_time;
        }
    };

    priority_queue<RunningTask,vector<RunningTask>,finish_cmp> running;

    unordered_map<string,int> available;
    for(auto &it:resources){
        available[it.first]=it.second.total_capacity;
    }

    int time=0;

    vector<pair<string,pair<int,int>>> execution_order;

    while(!ready.empty() || !running.empty()){

        bool started = false;

        while(!ready.empty()){

            Task t = ready.top();

            // agar already failed hai toh usko skip karo
            if(status[t.id] != 0){
                execution_order.push_back({t.id,{time,-1}}); // mark as failed in execution order
                ready.pop();
                continue;
            }

            auto &res = t.resource_taken;

            // check resource availability
            if(available[res.resource_name_used] < res.capacity_used)
                break;

            ready.pop();

            // FAILURE CASE
            if(t.fail){

                execution_order.push_back({t.id,{time,-1}});

                if(tasks[t.id].retries > 0){
                    tasks[t.id].retries--;
                    // retry immediately at same tick
                    ready.push(tasks[t.id]);
                }
                else{
                    status[t.id] = -1; // permanent failure
                    propagate_failure(t.id, graph, status, time);
                }

                started = true;
                continue;
            }

            // NORMAL EXECUTION

            available[res.resource_name_used] -= res.capacity_used;

            running.push({t.id, time + t.duration});

            execution_order.push_back({t.id,{time,time + t.duration}});

            status[t.id] = 1; // completed (will actually complete later)

            started = true;
        }

        //  Advance time if nothing started
        if(!started){

            if(running.empty()) break;

            auto finished = running.top();
            running.pop();

            time = finished.finish_time;

            Task &t = tasks[finished.id];

            auto &res = t.resource_taken;

            // free resources
            available[res.resource_name_used] += res.capacity_used;

            // unlock neighbours
            for(auto &nbr : graph[finished.id]){

                if(status[nbr] != 0) continue;

                indegree[nbr]--;

                if(indegree[nbr] == 0){
                    ready.push(tasks[nbr]);
                }
            }
        }
    }

    return execution_order;
}

int main() {
    ios_base::sync_with_stdio(false);
    unordered_map<string,Task> tasks;
    unordered_map<string,Resource> resources;// this map will store the resource name and their total capacity
    cin.tie(NULL);
    unordered_map<string,int> status;
    unordered_map<string,int> task_start_time;
    while(true){
    string line;
    getline(cin,line);
    vector<string> v=input_func(line);
    if(ALLOWED_INPUTS.find(v[0])==ALLOWED_INPUTS.end()){
        cout<<"Invalid command!"<<endl;
        return 0;
    }
    if(v[0]=="TASK"){
        if(v.size()<4){
            cout<<"Invalid TASK command format!"<<endl;
            return 0;
        }
        Task t;
        t.id=v[1];
        t.duration=stoi(v[2]);
        t.priority=stoi(v[3]);
        tasks[t.id]=t;
    }
    else if(v[0]=="DEPEND"){
        if(v.size()<3){
            cout<<"Invalid DEPEND command format!"<<endl;
            return 0;
        }
        if(tasks.find(v[2])==tasks.end()){
            cout<<"Task not found!"<<endl;
            return 0;
        }
        tasks[v[1]].deps.push_back(v[2]);
    }
    else if(v[0]=="REQUIRE"){
        if(v.size()<4){
            cout<<"Invalid REQUIRE command format!"<<endl;
            return 0;
        }
        Resource_usage ru;
        ru.resource_name_used=v[2];
        ru.capacity_used=stoi(v[3]);
        string task_id=v[1];
        if(tasks.find(task_id)==tasks.end()){
            cout<<"Task not found!"<<endl;
            return 0;
        }
        tasks[task_id].resource_taken=ru;
    }
    else if(v[0]=="RESOURCE"){
        if(v.size()<3){
            cout<<"Invalid RESOURCE command format!"<<endl;
            return 0;
        }
        Resource r;
        r.name=v[1];
        r.total_capacity=stoi(v[2]);
        resources[r.name]=r;
    }
    else if(v[0]=="RUN"){
        // vector<string> topo_order=order_status(tasks); // this only stores the topological order
        // But we need actual execution order which is based on the priority and also on the resources available and also on the dependencies
        vector<pair<string, pair<int, int>>> result=schedule_tasks(tasks,resources,status);
        for(auto it:result){
            cout<<"STARTED"<<" "<<it.first<<" "<<it.second.first<<endl;
            if(it.second.second==-1 && status[it.first]==-1){
                cout<<"FAILED"<<" "<<it.first<<" "<<it.second.first<<"failed"<<endl;
                continue;
            }
            if(status[it.first]==-2){
                cout<<"FAILED"<<" "<<it.first<<" "<<it.second.first<<"dependency_failed"<<endl;
                continue;
            }
            cout<<"COMPLETED"<<" "<<it.first<<" "<<it.second.second<<endl;
            task_start_time[it.first]=it.second.first;
        }
        cout<<endl;
    }
    else if(v[0]=="STATUS"){
        if(v.size()<2){
            cout<<"Invalid STATUS command format!"<<endl;
            return 0;
        }
        if(status.find(v[1])!=status.end()){
            cout<<"COMPLETED"<<task_start_time[v[1]]<<" "<<task_start_time[v[1]]+tasks[v[1]].duration<<endl;
        } 
        if(status.find(v[1])==status.end()){
            cout<<v[1]<<": "<<"PENDING"<<endl;
        }
        if(status[v[1]]==-1){
            cout<<v[1]<<": "<<"FAILED"<<<<"failed"<<endl;
        }
        if(status[v[1]]==-2){
            cout<<v[1]<<": "<<"FAILED"<<" "<<"DEPENDENCY_FAILED"<<endl;
        }
    }
    else if(v[0]=="ORDER"){
        vector<string> topo_order=order_status(tasks);
        for(auto it:topo_order){
            cout<<it<<" ";
        }
        cout<<endl;
    }
    else if(v[0]=="FAIL"){
        if(v.size()<2){
            cout<<"Invalid FAIL command format!"<<endl;
            return 0;
        }
        if(tasks.find(v[1])==tasks.end()){
            cout<<"Task not found!"<<endl;
            return 0;
        }
        tasks[v[1]].fail=1;
    }
    else if(v[0]=="RETRY"){
        if(v.size()<2){
            cout<<"Invalid RETRY command format!"<<endl;
            return 0;
        }
        if(tasks.find(v[1])==tasks.end()){
            cout<<"Task not found!"<<endl;
            return 0;
        }
        tasks[v[1]].retries++;
    }else if(v[0]=="END"){
        break;
    }
}
    return 0;
} 



