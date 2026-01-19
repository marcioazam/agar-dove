# ADR-001: Refactoring Infrastructure Setup

## Status
Accepted

## Context
The agar-lite-server codebase has grown organically and now suffers from readability and maintainability issues. Several files exceed 500+ lines, contain mixed responsibilities, and exhibit tight coupling. We need to establish infrastructure to support systematic refactoring while preserving functionality.

## Decision
We will implement a comprehensive refactoring infrastructure with the following components:

### Directory Structure
- `src/core/` - Core game logic modules
- `src/network/` - Network layer modules  
- `src/config/` - Configuration management modules
- `src/utils/` - Utility modules
- `include/agar_server/` - Public interfaces

### Error Handling Strategy
- Implement Result<T, E> pattern for expected errors
- Use structured error types (ConfigError, NetworkError, GameError, RefactoringError)
- Reserve exceptions for programming/infrastructure errors only

### Dependency Injection
- Simple DIContainer for component lifetime management
- Support singleton and transient lifetimes
- Enable testability through interface injection

### Code Analysis Tools
- CodeAnalyzer class for measuring complexity, coupling, naming consistency
- Automated detection of files exceeding size limits (500+ lines)
- Cyclomatic complexity analysis (target ≤10)
- Nesting depth analysis (target ≤3)
- Naming convention validation

### Testing Framework
- Catch2 for unit testing with AAA pattern
- RapidCheck for property-based testing (100+ iterations)
- Dual testing approach: unit tests for examples, property tests for invariants

## Consequences

### Positive
- Structured approach to refactoring with safety guarantees
- Clear separation of concerns through interfaces
- Testable architecture through dependency injection
- Automated quality metrics to guide refactoring decisions
- Type-safe error handling without exception overhead

### Negative
- Additional complexity in initial setup
- Learning curve for Result pattern and DI container
- Requires discipline to maintain architectural boundaries

### Neutral
- Migration from existing patterns will be gradual
- Some existing code will need adaptation to new interfaces

## Alternatives Considered

### Exception-based Error Handling
Rejected because exceptions have performance overhead and make control flow less explicit for expected error conditions.

### Manual Dependency Management
Rejected because it makes testing difficult and increases coupling between components.

### Single Large Refactoring
Rejected because it's risky and makes it difficult to validate incremental progress.

## Implementation Notes
- All new code must use Result pattern for error handling
- All components must implement interfaces for testability
- Code analyzer will be run before each refactoring step
- Property tests must validate correctness properties from design document