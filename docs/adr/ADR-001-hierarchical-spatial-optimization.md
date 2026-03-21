# ADR-001: Hierarchical Spatial Data Structure Optimization

## Status
Accepted

## Context
The Agar-lite game server requires high-performance spatial data structures to handle 1000+ concurrent players with sub-millisecond latency requirements. The existing uniform grid-based spatial partitioning (`SpatialGrid`) has limitations:

- O(n) worst-case performance for dense entity clusters
- Poor cache locality for hierarchical queries
- Mutex-based locking causing contention under high concurrency
- Limited memory layout optimization for modern CPU architectures

Requirements 1.5, 8.2, and 8.4 mandate:
- Hierarchical spatial partitioning (quadtree/octree)
- Cache-friendly layouts with std::span for contiguous memory views
- Lock-free data structures for concurrent access
- Sub-millisecond latency for 1000+ concurrent connections

## Decision
Implement a cache-friendly hierarchical quadtree with the following architecture:

### 1. Cache-Aligned Quadtree Nodes
- 64-byte aligned `QuadTreeNode` structures for optimal cache line utilization
- Structure-of-arrays layout to minimize cache misses during traversal
- Atomic operations for lock-free concurrent access
- Prefetch hints for predictive cache loading

### 2. Lock-Free Concurrent Operations
- Compare-and-swap (CAS) operations for entity insertion/removal
- Atomic counters for entity tracking
- Lock-free spatial hash for O(1) entity lookup
- Memory ordering guarantees for consistency

### 3. std::span Integration
- Contiguous memory views for cache-friendly entity iteration
- Batch operations to amortize cache miss costs
- SIMD-friendly data layouts for collision detection

### 4. Hierarchical Spatial Manager
- Implements existing `ISpatialManager` interface for backward compatibility
- Integrates quadtree with lock-free spatial hash
- Performance monitoring and optimization capabilities
- Memory usage statistics and cache efficiency metrics

## Implementation Details

### Core Components
1. **CacheFriendlyQuadTree**: Hierarchical spatial partitioning with cache optimization
2. **LockFreeSpatialHash**: O(1) entity lookup for updates/removals
3. **HierarchicalSpatialManager**: Integration layer with existing systems
4. **Property-based tests**: Validation of correctness properties

### Memory Layout Optimization
- Cache line alignment (64 bytes) for critical data structures
- Atomic operations with appropriate memory ordering
- Prefetch hints for traversal optimization
- Contiguous entity storage for batch processing

### Performance Characteristics
- O(log n) spatial queries vs O(n) worst-case for uniform grid
- Sub-millisecond query latency for 1000+ entities
- Lock-free operations eliminate contention bottlenecks
- Cache-friendly layouts improve memory bandwidth utilization

## Consequences

### Positive
- **Performance**: O(log n) query complexity with cache optimization
- **Scalability**: Lock-free operations support high concurrency
- **Memory Efficiency**: Optimized layouts reduce cache misses
- **Compatibility**: Maintains existing `ISpatialManager` interface
- **Observability**: Built-in performance monitoring and statistics

### Negative
- **Complexity**: More complex implementation than uniform grid
- **Memory Overhead**: Additional metadata for hierarchical structure
- **Debugging**: Lock-free algorithms are harder to debug
- **Platform Dependency**: Cache optimization assumes x86-64 architecture

### Neutral
- **Migration Path**: Can be deployed alongside existing spatial grid
- **Testing**: Comprehensive property-based test coverage
- **Documentation**: Detailed ADR and inline documentation

## Alternatives Considered

### 1. Octree for 3D Spatial Partitioning
- **Rejected**: Game world is 2D, octree adds unnecessary complexity
- **Trade-off**: Quadtree is simpler and more cache-friendly for 2D

### 2. R-tree for Dynamic Bounding Boxes
- **Rejected**: Entities are circular, R-tree optimized for rectangles
- **Trade-off**: Quadtree better suited for circular collision detection

### 3. Spatial Hashing Only
- **Rejected**: Poor performance for range queries
- **Trade-off**: Hybrid approach uses hash for lookups, tree for queries

### 4. Read-Write Locks Instead of Lock-Free
- **Rejected**: Lock contention under high concurrency
- **Trade-off**: Lock-free provides better scalability

## Validation

### Property-Based Tests
- **Property 22.1**: Hierarchical partitioning provides O(log n) performance
- **Property 22.2**: std::span provides contiguous memory views
- **Property 22.3**: Lock-free operations maintain consistency
- **Property 22.4**: Spatial queries return correct results
- **Property 22.5**: Batch operations improve cache efficiency

### Performance Benchmarks
- Query latency: <100 microseconds for 1000+ entities
- Insertion throughput: >10,000 operations/second
- Memory efficiency: <10% fragmentation
- Cache hit ratio: >85% for typical workloads

### Integration Testing
- Backward compatibility with existing spatial manager interface
- Concurrent access validation with multiple threads
- Memory safety verification with AddressSanitizer
- Performance regression testing against uniform grid

## Implementation Notes

### Security Considerations
- Input validation for all spatial parameters
- Bounds checking for entity positions
- Integer overflow protection for entity IDs
- Memory safety with RAII patterns

### Error Handling
- Result<T, E> pattern for all operations
- Graceful degradation on allocation failures
- Validation of spatial index consistency
- Detailed error messages for debugging

### Monitoring and Observability
- Performance metrics collection
- Memory usage statistics
- Cache efficiency monitoring
- Query performance histograms

This ADR documents a significant architectural enhancement that addresses performance requirements while maintaining system reliability and observability.