import React, { ReactNode, ErrorInfo, Component } from 'react';

interface ErrorBoundaryProps {
  children: ReactNode;
  fallback?: ReactNode | ((error: Error) => ReactNode);
  onError?: (error: Error, errorInfo: ErrorInfo) => void;
}

// React error boundaries require class component lifecycle methods
// (getDerivedStateFromError / componentDidCatch) which have no hook
// equivalent. This internal class handles those requirements while the
// exported ErrorBoundary is a functional component.
class ErrorBoundaryInner extends Component<ErrorBoundaryProps, { hasError: boolean; error: Error | null }> {
  constructor(props: ErrorBoundaryProps) {
    super(props);
    this.state = { hasError: false, error: null };
  }

  static getDerivedStateFromError(error: Error) {
    return { hasError: true, error };
  }

  componentDidCatch(error: Error, errorInfo: ErrorInfo) {
    console.error('[ErrorBoundary] Caught:', error, errorInfo);
    this.props.onError?.(error, errorInfo);
  }

  render() {
    if (this.state.hasError) {
      if (this.props.fallback) {
        if (typeof this.props.fallback === 'function') {
          return (this.props.fallback as (error: Error) => ReactNode)(this.state.error!);
        }
        return this.props.fallback;
      }
      return <DefaultFallback error={this.state.error!} />;
    }
    return this.props.children;
  }
}

const ErrorBoundary: React.FC<ErrorBoundaryProps> = (props) => {
  return <ErrorBoundaryInner {...props} />;
};

function DefaultFallback({ error }: { error: Error }) {
  return (
    <div className="error-boundary-fallback">
      <h2>Something went wrong</h2>
      <p>{error.message}</p>
      <button onClick={() => window.location.reload()}>
        Reload Page
      </button>
    </div>
  );
}

export default ErrorBoundary;
export { ErrorBoundary };
