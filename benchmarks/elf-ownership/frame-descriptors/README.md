# Private snapshot descriptor reuse

One persistent comparison retained freed descriptor storage in a bounded free list after removing the hash entry and releasing its backing frame. A limit of zero used ordinary allocation. The other two modes kept up to 4,096 or 16,384 descriptors. Each VM verified the JavaScript DOM and exit status on all 16 launches.

The larger pool reused descriptors 402,443 times after 11,097 allocations in the first VM. The ordinary trial performed 413,479 allocations and frees. That reduction did not shorten startup. The means over launches 2–16 were 341.8 and 405.5 ms for the larger pool, 342.1 and 348.3 ms for the smaller pool and 341.7 and 345.9 ms for ordinary allocation. Apple Container averaged 213.0 and 223.7 ms. [Measurements](persistent.csv) and [pool patch](pool.patch).

A separate weak hash table indexed source addresses and sampled content. Its candidates named frame slots, and reuse required a live slot and a full byte comparison. It found eight usable frames in the first VM and six in the second among more than 391,000 lookups per VM. Address and sample matches mostly identified slots whose current contents differed. Its means were 341.2 and 344.7 ms versus 341.2 and 343.6 ms for the control. [Address hint trials](source-hint.csv) and [patch](source-hint.patch).

Pool counters record fresh allocations, reuse, frees, returned descriptors and high-water count. Address hint counters record eligible lookups, address-and-sample matches, live-slot checks, verified reuse, installed entries, full hashes and ordinary interning hits. [Per-VM counters](counters.csv)
