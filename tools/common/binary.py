def require(condition, message):
    if not condition:
        raise ValueError(message)


def align(number, boundary):
    return (number + boundary - 1) & -boundary
