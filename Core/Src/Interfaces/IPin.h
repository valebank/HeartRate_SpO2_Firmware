#ifndef IPIN_H_
#define IPIN_H_

class IPin
{
public:
  enum ActivityEnum
  {
    Low,
    High
  };

public:
  virtual ~IPin() {}
  virtual void Clear() = 0;
  virtual bool Get() const = 0;
  virtual void Set() = 0;
  virtual void Toggle() = 0;
};

#endif /* IPIN_H_ */
