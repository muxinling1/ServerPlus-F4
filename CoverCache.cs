using System;
using System.Collections.Generic;

// Shared by the local preview thread and the network workers. No I/O inside the lock.
internal sealed class CoverCache {
    readonly int limit;
    readonly LinkedList<KeyValuePair<string,byte[]>> recent=new LinkedList<KeyValuePair<string,byte[]>>();
    readonly Dictionary<string,LinkedListNode<KeyValuePair<string,byte[]>>> byKey
        =new Dictionary<string,LinkedListNode<KeyValuePair<string,byte[]>>>(StringComparer.Ordinal);
    internal CoverCache(int capacity){
        if(capacity<=0)throw new ArgumentOutOfRangeException("capacity");
        limit=capacity;
    }
    internal byte[] Get(string key){
        lock(recent){
            LinkedListNode<KeyValuePair<string,byte[]>> node;
            if(!byKey.TryGetValue(key,out node))return null;
            recent.Remove(node);recent.AddFirst(node);
            return node.Value.Value;
        }
    }
    internal void Put(string key,byte[] pixels){
        if(pixels==null || String.IsNullOrEmpty(key))return;
        lock(recent){
            LinkedListNode<KeyValuePair<string,byte[]>> old;
            if(byKey.TryGetValue(key,out old))recent.Remove(old);
            else if(recent.Count==limit){
                byKey.Remove(recent.Last.Value.Key);
                recent.RemoveLast();
            }
            byKey[key]=recent.AddFirst(new KeyValuePair<string,byte[]>(key,pixels));
        }
    }
}
